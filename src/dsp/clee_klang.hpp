// cleebration Rack – Familie „Klang“ (Stufe 4): Balg (Akkordeon/Bandoneon), Saite (Kontrabass), Echo, Raum.
// Kern ohne Rack-Abhängigkeit (testbar mit tests/test_dsp.cpp). Signale normiert (±1 ≈ ±5 V).
#pragma once
#include "clee_werk.hpp"
#include <vector>

namespace clee {

// Bandpass-Helfer (SVF), Rückgabe Bandpass mit Verstärkung 1 bei der Mittenfrequenz
struct Resonanz {
	Svf s;
	float process(float x, float f, float q, float sr) {
		float g = std::tan(PI_F * clampf(f / sr, 1e-5f, 0.45f));
		float k = 1.f / std::max(q, 0.1f);
		s.process(x, g, k);
		return s.bp * k;
	}
};

// ---------------------------------------------------------------- Balg (Akkordeon / Bandoneon)
static const int REGISTER_ZAHL = 5;
static const char* const REGISTER_NAME[REGISTER_ZAHL] = {"Bandoneon 8'", "Bandoneon 8' + 16'", "Musette (3 Zungen)",
                                                          "Akkordeon 8' + 4'", "Bass 16'"};
struct Zungenplan {
	int n;
	int okt[3];
	float verstimmt[3];  // in Vielfachen von TREMOLO (Cent)
	float pegel[3];
	bool bandoneon;      // dunklerer Körper
};
inline const Zungenplan& zungenplan(int r) {
	static const Zungenplan Z[REGISTER_ZAHL] = {
	    {1, {0, 0, 0}, {0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, true},
	    {2, {0, -1, 0}, {0.f, 0.15f, 0.f}, {1.f, 0.7f, 0.f}, true},
	    {3, {0, 0, 0}, {0.f, 1.f, -1.f}, {1.f, 0.8f, 0.8f}, false},
	    {2, {0, 1, 0}, {0.f, 0.3f, 0.f}, {1.f, 0.5f, 0.f}, false},
	    {1, {-1, 0, 0}, {0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, true},
	};
	return Z[std::max(0, std::min(REGISTER_ZAHL - 1, r))];
}

struct Zunge {
	float phase = 0.f;
	// Zungenklang: schmaler Puls (mit PolyBLEP) + etwas Säge
	float process(float freq, float sr) {
		float dt = clampf(freq / sr, 0.f, 0.45f);
		const float duty = 0.32f;
		float p = phase < duty ? 1.f : -1.f;
		p += polyBlep(phase, dt);
		float t2 = phase - duty;
		if (t2 < 0.f) t2 += 1.f;
		p -= polyBlep(t2, dt);
		float saw = 2.f * phase - 1.f - polyBlep(phase, dt);
		phase += dt;
		if (phase >= 1.f) phase -= 1.f;
		return 0.55f * (p - (2.f * duty - 1.f)) + 0.45f * saw;  // Puls ohne Gleichanteil
	}
};

struct BalgStimme {
	Zunge z[3];
	float env = 0.f;
	float lp1 = 0.f, lp2 = 0.f;
	Resonanz k1, k2;

	// druck 0..1 (Balg), farbe 0..1, tremolo Cent, ansprache 0..1 (0 = schnell), koerper 0..1
	float process(float freq, bool gate, float druck, int reg, float tremolo, float farbe, float ansprache, float koerper, float sr) {
		const Zungenplan& Z = zungenplan(reg);
		float ziel = gate ? clampf(druck, 0.f, 1.f) : 0.f;
		float tA = 0.004f + 0.08f * clampf(ansprache, 0.f, 1.f);
		float tau = ziel > env ? tA : 0.045f;
		env += (ziel - env) * (1.f - std::exp(-1.f / (tau * sr)));
		if (env < 1e-6f && !gate) env = 0.f;
		// Zunge spricht beim Einsatz minimal tief an
		float anspr = ziel > 0.f ? clampf(env / std::max(ziel, 1e-3f), 0.f, 1.f) : 1.f;
		float bend = 1.f - 0.004f * (1.f - anspr);
		float x = 0.f, norm = 0.f;
		for (int i = 0; i < Z.n; i++) {
			float f = freq * std::pow(2.f, Z.okt[i] + Z.verstimmt[i] * tremolo / 1200.f) * bend;
			x += Z.pegel[i] * z[i].process(f, sr);
			norm += Z.pegel[i];
		}
		x /= std::max(norm, 1e-3f);
		// Helligkeit folgt Druck und FARBE (zwei Einpol-Tiefpässe)
		float fc = 250.f * std::pow(2.f, 1.f + 5.f * clampf(farbe, 0.f, 1.f)) * (0.35f + 0.65f * env);
		fc = std::max(fc, freq * 1.5f);
		float a = 1.f - std::exp(-2.f * PI_F * std::min(fc / sr, 0.45f));
		lp1 += a * (x - lp1);
		lp2 += a * (lp1 - lp2);
		// Körper/Gehäuse: zwei Resonanzen (Bandoneon dunkler)
		float f1 = Z.bandoneon ? 900.f : 1200.f, f2 = Z.bandoneon ? 2100.f : 2800.f;
		float body = 0.5f * k1.process(lp2, f1, 2.5f, sr) + 0.35f * k2.process(lp2, f2, 3.f, sr);
		float y = lp2 + clampf(koerper, 0.f, 1.f) * body;
		return softClip(1.5f * y) * std::pow(env, 1.2f);
	}
};

// ---------------------------------------------------------------- Saite (Karplus-Strong, Kontrabass)
struct SaiteStimme {
	std::vector<float> buf;
	int w = 0;
	float last = 0.f;
	std::vector<float> exc;  // Anregung beim Zupfen
	int excPos = 0;
	float bowLp = 0.f;
	Resonanz k1, k2;
	Rng rng;
	float dcX = 0.f, dcY = 0.f;

	void init(float sr) {
		int n = 1;
		while (n < (int) (sr / 18.f) + 8) n <<= 1;
		buf.assign(n, 0.f);
		w = 0;
	}
	float rnd() { return ((rng.next() >> 8) & 0xFFFF) / 32768.f - 1.f; }

	// Zupfen: Rauschstoß, gefiltert nach HELLIGKEIT, Kamm nach Anschlagposition
	void zupfen(float freq, float hell, float position, float staerke, float sr) {
		int n = std::max(2, (int) (sr / std::max(freq, 18.f)));
		exc.assign(n, 0.f);
		float lp = 0.f, a = 0.08f + 0.9f * clampf(hell, 0.f, 1.f);
		for (int i = 0; i < n; i++) {
			lp += a * (rnd() - lp);
			exc[i] = lp;
		}
		int d = std::max(1, (int) (clampf(position, 0.02f, 0.5f) * n));
		for (int i = n - 1; i >= d; i--) exc[i] -= exc[i - d];
		float peak = 1e-6f;
		for (float e : exc) peak = std::max(peak, std::fabs(e));
		for (float& e : exc) e *= staerke / peak;
		excPos = 0;
	}

	// dauer 0..1 → Nachklingzeit 0,3 … 12 s; hell 0..1; bogen 0..1 (Dauer-Anregung)
	float process(float freq, float dauer, float hell, float bogen, float koerper, float sr) {
		if (buf.empty()) init(sr);
		freq = clampf(freq, 18.f, sr * 0.2f);
		int N = (int) buf.size();
		// Schleifenfilter: y = g · ((1-b)·x + b·x_alt), Gruppenlaufzeit ≈ b
		float b = 0.5f * (1.f - clampf(hell, 0.f, 1.f)) + 0.02f;
		float t60 = 0.3f * std::pow(40.f, clampf(dauer, 0.f, 1.f));
		float g = std::pow(10.f, -3.f / (t60 * freq));
		float periode = sr / freq;
		float D = clampf(periode - b, 2.f, (float) N - 4.f);
		// Lesen mit linearer Interpolation (verzögert zusätzlich um den Bruchteil → in D enthalten)
		float rp = (float) w - D;
		while (rp < 0.f) rp += N;
		int i0 = (int) rp;
		float fr = rp - i0;
		float x = buf[i0 & (N - 1)] * (1.f - fr) + buf[(i0 + 1) & (N - 1)] * fr;
		float y = g * ((1.f - b) * x + b * last);
		last = x;
		// Anregung
		float e = 0.f;
		if (excPos < (int) exc.size()) e = exc[excPos++];
		if (bogen > 0.f) {
			bowLp += 0.2f * (rnd() - bowLp);
			e += 0.1f * bogen * bowLp;
		}
		float v = y + e;
		v = softClip(v * 0.8f) / 0.8f;  // Schutz bei Bogen + Zupfen
		buf[w] = v;
		w = (w + 1) & (N - 1);
		// Gleichanteil entfernen, Körper (Kontrabass-Resonanzen) dazu
		dcY = v - dcX + 0.995f * dcY;
		dcX = v;
		float body = 0.6f * k1.process(dcY, 98.f, 3.f, sr) + 0.4f * k2.process(dcY, 230.f, 4.f, sr);
		return dcY + clampf(koerper, 0.f, 1.f) * body;
	}
};

// ---------------------------------------------------------------- Echo
struct EchoKern {
	std::vector<float> l, r;
	int w = 0;
	float zeit = -1.f;  // geglättete Zeit in Samples
	float lpL = 0.f, lpR = 0.f;

	void init(float sr, float maxSek = 2.1f) {
		int n = 1;
		while (n < (int) (sr * maxSek) + 8) n <<= 1;
		l.assign(n, 0.f);
		r.assign(n, 0.f);
		w = 0;
		zeit = -1.f;
	}
	float lese(const std::vector<float>& b, float d) const {
		int N = (int) b.size();
		float rp = (float) w - d;
		while (rp < 0.f) rp += N;
		int i0 = (int) rp;
		float fr = rp - i0;
		return b[i0 & (N - 1)] * (1.f - fr) + b[(i0 + 1) & (N - 1)] * fr;
	}
	// sek: Echozeit; wieder: Rückkopplung 0..1,05; farbe 0..1 (dunkel → hell); pingpong; Rückgabe nass L/R
	void process(float inL, float inR, float sek, float wieder, float farbe, bool pingpong, float sr, float& outL, float& outR) {
		if (l.empty()) init(sr);
		int N = (int) l.size();
		float ziel = clampf(sek * sr, 1.f, (float) N - 4.f);
		if (zeit < 0.f) zeit = ziel;
		zeit += (ziel - zeit) * (1.f - std::exp(-1.f / (0.08f * sr)));  // weiches Gleiten wie Band
		float dl = lese(l, zeit), dr = lese(r, zeit);
		float fc = 800.f * std::pow(2.f, 4.5f * clampf(farbe, 0.f, 1.f));
		float a = 1.f - std::exp(-2.f * PI_F * std::min(fc / sr, 0.45f));
		lpL += a * (dl - lpL);
		lpR += a * (dr - lpR);
		float fb = clampf(wieder, 0.f, 1.05f);
		float nl, nr;
		if (pingpong) {
			// Eingang (Summe) links hinein, Rückkopplung springt zwischen links und rechts
			nl = 0.5f * (inL + inR) + fb * lpR;
			nr = fb * lpL;
		}
		else {
			nl = inL + fb * lpL;
			nr = inR + fb * lpR;
		}
		l[w] = softClip(nl * 0.5f) * 2.f;
		r[w] = softClip(nr * 0.5f) * 2.f;
		w = (w + 1) & (N - 1);
		outL = dl;
		outR = dr;
	}
};

// ---------------------------------------------------------------- Raum (Hall, 8-fach-Rückkopplungsnetz)
struct RaumKern {
	static const int L = 8;
	std::vector<float> line[L];
	int w[L] = {};
	float lp[L] = {};
	std::vector<float> pre;
	int pw = 0;
	struct Allpass {
		std::vector<float> b;
		int i = 0;
		float process(float x, float g) {
			float d = b[i];
			float y = -g * x + d;
			b[i] = x + g * y;
			i = (i + 1) % (int) b.size();
			return y;
		}
	} ap[4];
	float sr = 0.f;

	void init(float sampleRate) {
		sr = sampleRate;
		const float maxMs = 70.f * 2.f;
		for (int i = 0; i < L; i++) {
			line[i].assign((size_t) (maxMs * 0.001f * sr) + 8, 0.f);
			w[i] = 0;
			lp[i] = 0.f;
		}
		pre.assign((size_t) (0.25f * sr) + 8, 0.f);
		pw = 0;
		const float apMs[4] = {4.77f, 3.59f, 12.73f, 9.31f};
		for (int i = 0; i < 4; i++) {
			ap[i].b.assign((size_t) (apMs[i] * 0.001f * sr) + 1, 0.f);
			ap[i].i = 0;
		}
	}

	// groesse 0..1, nachhall 0..1 (0,3 … 20 s), daempfung 0..1, vorzeit 0..1 (0 … 200 ms), breite 0..1
	void process(float inL, float inR, float groesse, float nachhall, float daempfung, float vorzeit, float breite,
	             float& outL, float& outR) {
		static const float BASIS_MS[L] = {29.7f, 37.1f, 41.1f, 43.7f, 47.9f, 53.3f, 59.9f, 67.1f};
		float s = 0.4f + 1.6f * clampf(groesse, 0.f, 1.f) * 0.75f;  // 0,4 … 1,6
		float t60 = 0.3f * std::pow(66.f, clampf(nachhall, 0.f, 1.f));
		// Vorverzögerung
		int P = (int) pre.size();
		pre[pw] = 0.5f * (inL + inR);
		int pd = (int) (clampf(vorzeit, 0.f, 1.f) * 0.2f * sr);
		float x = pre[(pw - pd + P) % P];
		pw = (pw + 1) % P;
		// Diffusion
		for (int i = 0; i < 4; i++) x = ap[i].process(x, 0.6f);
		// Netz lesen
		float v[L];
		float fc = 1500.f * std::pow(2.f, 4.f * (1.f - clampf(daempfung, 0.f, 1.f)));
		float a = 1.f - std::exp(-2.f * PI_F * std::min(fc / sr, 0.45f));
		for (int i = 0; i < L; i++) {
			int n = (int) line[i].size();
			int d = std::min(n - 2, std::max(2, (int) (BASIS_MS[i] * s * 0.001f * sr)));
			float y = line[i][(w[i] - d + n) % n];
			float g = std::pow(10.f, -3.f * d / (t60 * sr));
			lp[i] += a * (y - lp[i]);
			v[i] = lp[i] * g;
		}
		// Householder-Mischung: v - 2/L · Summe
		float sum = 0.f;
		for (int i = 0; i < L; i++) sum += v[i];
		sum *= 2.f / L;
		float oL = 0.f, oR = 0.f;
		for (int i = 0; i < L; i++) {
			float m = v[i] - sum;
			int n = (int) line[i].size();
			line[i][w[i]] = m + x * ((i & 1) ? 1.f : -1.f) * 0.35f;
			w[i] = (w[i] + 1) % n;
			if (i & 1) oR += v[i] * ((i & 2) ? 1.f : -1.f);
			else oL += v[i] * ((i & 2) ? 1.f : -1.f);
		}
		oL *= 0.5f;
		oR *= 0.5f;
		float m = 0.5f * (oL + oR), sd = 0.5f * (oL - oR) * clampf(breite, 0.f, 1.f);
		outL = m + sd;
		outR = m - sd;
	}
};

} // namespace clee
