// cleebration Rack – Klangkern ohne Rack-Abhängigkeit (testbar mit tests/test_dsp.cpp).
// Alle Signale intern normiert (Audio ±1, Hüllkurve 0..1); das Modul skaliert auf Volt.
#pragma once
#include <algorithm>
#include <cmath>

namespace clee {

static const float PI_F = 3.14159265358979f;
static const float FREQ_C4_HZ = 261.6256f;

inline float clampf(float x, float lo, float hi) { return std::min(std::max(x, lo), hi); }

// Weiche Sättigung (rationale tanh-Näherung, für |x| > 3 begrenzt auf ±1)
inline float softClip(float x) {
	x = clampf(x, -3.f, 3.f);
	return x * (27.f + x * x) / (27.f + 9.f * x * x);
}

// PolyBLEP-Korrektur für Sprünge bei Phase t (0..1), Phasenschritt dt
inline float polyBlep(float t, float dt) {
	if (t < dt) {
		t /= dt;
		return t + t - t * t - 1.f;
	}
	if (t > 1.f - dt) {
		t = (t - 1.f) / dt;
		return t * t + t + t + 1.f;
	}
	return 0.f;
}

// Flankenerkennung mit Hysterese (Volt)
struct Schmitt {
	bool high = false;
	// true genau bei steigender Flanke
	bool process(float v, float lo = 0.1f, float hi = 1.f) {
		if (high) {
			if (v <= lo) high = false;
		}
		else if (v >= hi) {
			high = true;
			return true;
		}
		return false;
	}
};

// ---------------------------------------------------------------- Ton (VCO)
struct ToneOsc {
	float phase = 0.f;
	float sin = 0.f, tri = 0.f, saw = 0.f, sqr = 0.f;

	// freq in Hz, pw 0..1, sync = Phase auf 0 setzen
	void process(float freq, float sampleRate, float pw, bool sync) {
		float dt = clampf(freq / sampleRate, 0.f, 0.45f);
		if (sync) phase = 0.f;
		pw = clampf(pw, 0.03f, 0.97f);

		sin = std::sin(2.f * PI_F * phase);
		float tp = phase + 0.25f;
		tp -= std::floor(tp);
		tri = 1.f - 4.f * std::fabs(tp - 0.5f);
		saw = 2.f * phase - 1.f - polyBlep(phase, dt);
		// Rechteck = Differenz zweier verschobener Sägezähne (je mit eigener BLEP-Korrektur):
		// gleichanteilsfrei bei jeder Pulsbreite und ohne Rundungs-Spitzen
		float p2 = phase + (1.f - pw);
		if (p2 >= 1.f) p2 -= 1.f;
		float saw2 = 2.f * p2 - 1.f - polyBlep(p2, dt);
		sqr = saw - saw2;

		phase += dt;
		if (phase >= 1.f) phase -= 1.f;
	}

	// morph 0..3: Sinus → Dreieck → Sägezahn → Rechteck
	float morph(float m) const {
		m = clampf(m, 0.f, 3.f);
		const float w[4] = {sin, tri, saw, sqr};
		int i = std::min((int) m, 2);
		float f = m - i;
		return w[i] + (w[i + 1] - w[i]) * f;
	}
};

// ---------------------------------------------------------------- Sieb (VCF)
// Modus 0 = Tiefpass 24 dB (Kaskade), 1 = Tiefpass 12 dB, 2 = Bandpass, 3 = Hochpass
struct Svf {
	float ic1 = 0.f, ic2 = 0.f;
	float lp = 0.f, bp = 0.f, hp = 0.f;
	void process(float v0, float g, float k) {
		float a1 = 1.f / (1.f + g * (g + k));
		float a2 = g * a1;
		float a3 = g * a2;
		float v3 = v0 - ic2;
		float v1 = a1 * ic1 + a2 * v3;
		float v2 = ic2 + a2 * ic1 + a3 * v3;
		ic1 = 2.f * v1 - ic1;
		ic2 = 2.f * v2 - ic2;
		lp = v2;
		bp = v1;
		hp = v0 - k * v1 - v2;
	}
	void reset() { ic1 = ic2 = 0.f; }
};

struct Ladder {
	// 4 Einpol-Stufen mit Sättigung und Rückkopplung (2-fach überabgetastet)
	float y[4] = {0.f, 0.f, 0.f, 0.f};
	float out = 0.f;
	void process(float in, float fc, float sampleRate, float res) {
		float fs = 2.f * sampleRate;
		float fn = clampf(fc / fs, 0.f, 0.24f);
		// Einpol-Koeffizient, leicht vorverzerrt
		float g = 1.f - std::exp(-2.f * PI_F * fn);
		float k = 5.f * clampf(res, 0.f, 1.f);
		// Bassverlust bei hoher Resonanz teilweise ausgleichen
		float comp = 1.f + 0.4f * k;
		for (int os = 0; os < 2; os++) {
			float x = softClip(in * comp - k * y[3]);
			y[0] += g * (x - softClip(y[0]));
			y[1] += g * (softClip(y[0]) - softClip(y[1]));
			y[2] += g * (softClip(y[1]) - softClip(y[2]));
			y[3] += g * (softClip(y[2]) - softClip(y[3]));
		}
		out = y[3];
	}
	void reset() { y[0] = y[1] = y[2] = y[3] = 0.f; }
};

struct Filter {
	Svf svf;
	Ladder ladder;
	int lastMode = -1;

	// in ±1 (≈ ±5 V), fc Hz, res 0..1, drive 0..1
	float process(float in, float fc, float sampleRate, float res, float drive, int mode) {
		if (mode != lastMode) {
			svf.reset();
			ladder.reset();
			lastMode = mode;
		}
		res = clampf(res, 0.f, 1.f);
		float gainIn = 1.f + 4.f * clampf(drive, 0.f, 1.f);
		// Kleinsignal-Verstärkung 1 bei Drive 0, bis ca. ×2,2 und deutliche Sättigung bei Drive 1
		float x = softClip(in * gainIn) / std::sqrt(gainIn);
		fc = clampf(fc, 5.f, 0.45f * sampleRate);
		if (mode == 0) {
			ladder.process(x, fc, sampleRate, res);
			return ladder.out;
		}
		float g = std::tan(PI_F * std::min(fc / sampleRate, 0.49f));
		float k = 2.f - 2.02f * res;  // knapp negativ bei voller Resonanz → Selbstoszillation
		svf.process(x, g, k);
		// Zustände sanft begrenzen (Selbstoszillation stabil halten)
		svf.ic1 = softClip(svf.ic1 * 0.5f) * 2.f;
		if (mode == 1) return svf.lp;
		if (mode == 2) return svf.bp;
		return svf.hp;
	}
};

// ---------------------------------------------------------------- Bogen (ADSR)
struct Adsr {
	enum Stage { IDLE, ATTACK, DECAY, SUSTAIN, RELEASE };
	Stage stage = IDLE;
	float env = 0.f;
	bool gateWasHigh = false;
	float eocTimer = 0.f;  // Sekunden, solange > 0 ist ENDE-Ausgang hoch

	static float timeFromKnob(float k) { return 0.001f * std::pow(10000.f, clampf(k, 0.f, 1.f)); }

	// gate: Gate liegt an; retrig: steigende Flanke an NEU; freeRun: Schleife ohne Gate
	void process(bool gate, bool retrig, bool loop, bool freeRun, float a, float d, float s, float r, float sampleRate) {
		float dt = 1.f / sampleRate;
		bool active = gate || (loop && freeRun);
		if ((active && !gateWasHigh) || (retrig && active)) stage = ATTACK;
		if (!active && gateWasHigh && stage != IDLE) stage = RELEASE;
		gateWasHigh = active;
		s = clampf(s, 0.f, 1.f);

		switch (stage) {
			case ATTACK: {
				// Ziel 1,2 → bei 1,0 nach Zeit a (analoges Verhalten)
				float tau = a / std::log(6.f);
				env += (1.2f - env) * (1.f - std::exp(-dt / tau));
				if (env >= 1.f) {
					env = 1.f;
					stage = DECAY;
				}
			} break;
			case DECAY: {
				// In der Schleife fällt die Hüllkurve auf 0 (Auf-Ab-Zyklus), sonst auf S
				float target = loop ? 0.f : s;
				float tau = d / std::log(100.f);
				env += (target - env) * (1.f - std::exp(-dt / tau));
				if (env - target < 0.01f) {
					if (loop) {
						fireEoc();
						stage = ATTACK;
					}
					else {
						stage = SUSTAIN;
					}
				}
			} break;
			case SUSTAIN:
				env = s;
				if (loop) stage = ATTACK;
				break;
			case RELEASE: {
				float tau = r / std::log(100.f);
				env += (0.f - env) * (1.f - std::exp(-dt / tau));
				if (env < 0.001f) {
					env = 0.f;
					stage = IDLE;
					fireEoc();
				}
			} break;
			case IDLE:
				env = 0.f;
				break;
		}
		if (eocTimer > 0.f) eocTimer -= dt;
	}
	void fireEoc() { eocTimer = 0.001f; }
	bool eoc() const { return eocTimer > 0.f; }
};

// ---------------------------------------------------------------- Pegel (VCA)
// Pegelknopf 0..1 → quadratische Kurve (fühlt sich natürlicher an), CV 0..10 V
inline float vcaGain(float knob, float cvVolts) {
	float k = clampf(knob, 0.f, 1.f);
	return k * k * clampf(cvVolts / 10.f, 0.f, 1.f);
}

} // namespace clee
