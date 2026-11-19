// cleebration Rack – Familie „Zeit“ (Stufe 2): Takt, Welle, Schritte, Leiter.
// Kern ohne Rack-Abhängigkeit (testbar mit tests/test_dsp.cpp). Signale normiert, Module skalieren auf Volt.
#pragma once
#include "clee_dsp.hpp"
#include <cstdint>
#include <cstdio>

namespace clee {

// Verhältnisse für Takt-Ausgänge und Welle im Takt-Modus: ÷16 … ×16
static const int RATIO_COUNT = 13;
static const int RATIO_MUL[RATIO_COUNT] = {1, 1, 1, 1, 1, 1, 1, 2, 3, 4, 6, 8, 16};
static const int RATIO_DIV[RATIO_COUNT] = {16, 8, 6, 4, 3, 2, 1, 1, 1, 1, 1, 1, 1};
static const char* const RATIO_LABEL[RATIO_COUNT] = {"÷16", "÷8", "÷6", "÷4", "÷3", "÷2", "×1",
                                                     "×2", "×3", "×4", "×6", "×8", "×16"};
static const int RATIO_X1 = 6;

// Kleiner Zufallsgenerator (xorshift32), deterministisch testbar
struct Rng {
	uint32_t s = 0x9e3779b9u;
	uint32_t next() {
		s ^= s << 13;
		s ^= s >> 17;
		s ^= s << 5;
		return s;
	}
	int below(int n) { return (int) (next() % (uint32_t) n); }
};

// ---------------------------------------------------------------- Takt (Clock)
// Zählt Viertel (Schläge). Schlag-Zähler läuft modulo 96 = kgV aller Paar-Längen (2·Teiler) → nie Drift.
struct TaktCore {
	static const int WRAP = 96;
	double phase = 0.0;  // 0..1 innerhalb des Schlags
	int beat = 0;
	// externer Takt
	float sinceEdge = 0.f;
	float extPeriod = 0.f;  // 0 = noch unbekannt
	bool extFirst = true;   // erster Impuls nach Reset = Schlag 1 (kein Weiterzählen)

	void reset() {
		phase = 0.0;
		beat = 0;
		extFirst = true;
	}

	// interner Takt
	void advance(float dt, float bpm) {
		phase += (double) dt * bpm / 60.0;
		while (phase >= 1.0) {
			phase -= 1.0;
			beat = (beat + 1) % WRAP;
		}
	}

	// externer Takt: edge = steigende Flanke am EXT-Eingang (1 Impuls je Viertel)
	void advanceExt(float dt, bool edge) {
		sinceEdge += dt;
		if (edge) {
			if (!extFirst) {
				// Periode erst ab dem zweiten Impuls messbar
				extPeriod = sinceEdge;
				beat = (beat + 1) % WRAP;
			}
			extFirst = false;
			sinceEdge = 0.f;
			phase = 0.0;
			return;
		}
		// zwischen den Impulsen weiterlaufen, nie über den Schlag hinaus (wartet auf den nächsten Impuls)
		if (extPeriod > 0.f && !extFirst) phase = std::min(0.9999, phase + (double) dt / extPeriod);
	}

	// Tempo in BPM, das gerade gilt (für den BPM-Ausgang)
	float extBpm() const { return extPeriod > 0.f ? 60.f / extPeriod : 0.f; }

	// Gate eines Ausgangs mit Verhältnis mul/div und Swing 0..1 (0 = gerade, 1 = 75 %)
	bool gate(int mul, int div, float swing) const {
		double pos = ((double) beat + phase) * mul / div;  // in Ausgangs-Impulsen
		double q = std::fmod(pos, 2.0) * 0.5;              // Position im Impuls-Paar 0..1
		double start2 = 0.5 + 0.25 * clampf(swing, 0.f, 1.f);
		double w2 = std::min(0.25, (1.0 - start2) * 0.5);
		return q < 0.25 || (q >= start2 && q < start2 + w2);
	}
};

// ---------------------------------------------------------------- Welle (LFO)
struct WelleCore {
	float phase = 0.f;
	float sin = 0.f, tri = 0.f, saw = 0.f, sqr = 0.f;

	void process(float freq, float dt) {
		sin = std::sin(2.f * PI_F * phase);
		float tp = phase + 0.25f;
		tp -= std::floor(tp);
		tri = 1.f - 4.f * std::fabs(tp - 0.5f);
		saw = 2.f * phase - 1.f;
		sqr = phase < 0.5f ? 1.f : -1.f;
		phase += clampf(freq * dt, 0.f, 0.5f);
		phase -= std::floor(phase);
	}
	// morph 0..3: Sinus → Dreieck → Säge → Rechteck
	float morph(float m) const {
		m = clampf(m, 0.f, 3.f);
		const float w[4] = {sin, tri, saw, sqr};
		int i = std::min((int) m, 2);
		float f = m - i;
		return w[i] + (w[i + 1] - w[i]) * f;
	}
};

// Takt-Folger für Welle: misst die Periode des Takt-Eingangs und richtet die Phase alle `div` Impulse neu aus
struct TaktFolger {
	float since = 0.f;
	float period = 0.f;
	int count = 0;
	// gibt true zurück, wenn die Phase jetzt auf 0 gesetzt werden soll
	bool process(float dt, bool edge, int div) {
		since += dt;
		if (!edge) return false;
		if (since > 0.f && since < 100.f) period = since;
		since = 0.f;
		bool align = (count % div) == 0;
		count = (count + 1) % 96;
		return align;
	}
	float freq() const { return period > 0.f ? 1.f / period : 0.f; }
};

// ---------------------------------------------------------------- Schritte (Sequencer)
struct SchritteCore {
	enum Richtung { VOR, RUECK, PENDEL, ZUFALL };
	int step = 0;          // aktueller Schritt 0..7
	bool armed = true;     // nach Reset: nächster Takt spielt Schritt 1
	int dir = 1;           // für Pendel
	int zufallZaehler = 0;
	Rng rng;

	void reset() {
		armed = true;
		zufallZaehler = 0;
		dir = 1;
	}

	// Takt-Flanke: nächsten Schritt wählen. Gibt true zurück, wenn ein Durchlauf endet (ENDE-Impuls).
	bool clock(int length, int richtung) {
		length = std::max(1, std::min(8, length));
		if (armed) {
			armed = false;
			step = (richtung == RUECK) ? length - 1 : 0;
			dir = 1;
			zufallZaehler = 0;
			if (richtung == ZUFALL) step = rng.below(length);
			return false;
		}
		if (step >= length) step = length - 1;
		bool ende = false;
		switch (richtung) {
			case VOR:
				step++;
				if (step >= length) {
					step = 0;
					ende = true;
				}
				break;
			case RUECK:
				step--;
				if (step < 0) {
					step = length - 1;
					ende = true;
				}
				break;
			case PENDEL:
				if (length == 1) {
					step = 0;
					ende = true;
					break;
				}
				step += dir;
				if (step >= length - 1) {
					step = length - 1;
					dir = -1;
				}
				else if (step <= 0) {
					step = 0;
					dir = 1;
					ende = true;
				}
				break;
			case ZUFALL:
			default:
				// ENDE nach je `length` zufälligen Schritten
				step = rng.below(length);
				if (++zufallZaehler >= length) {
					zufallZaehler = 0;
					ende = true;
				}
				break;
		}
		return ende;
	}
	// Index, dessen Werte ausgegeben werden (vor dem ersten Takt: Schritt 1)
	int shown(int length, int richtung) const {
		if (armed) return (richtung == RUECK) ? std::max(1, std::min(8, length)) - 1 : 0;
		return std::min(step, std::max(1, std::min(8, length)) - 1);
	}
};

// ---------------------------------------------------------------- Leiter (Quantisierer)
static const int SKALA_COUNT = 10;
static const char* const SKALA_NAME[SKALA_COUNT] = {
    "Chromatisch", "Dur", "Moll (natürlich)", "Harmonisch Moll", "Dorisch",
    "Pentatonik Dur", "Pentatonik Moll", "Blues", "Ganzton", "Ungarisch Moll"};
// Bitmasken ab Grundton (Bit 0 = Grundton, Bit 11 = große Septime)
static const uint16_t SKALA_MASK[SKALA_COUNT] = {
    0xFFF,
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9),
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 7) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 8) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 6) | (1 << 7) | (1 << 8) | (1 << 11),
};
static const char* const NOTE_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "H"};

// Skala auf Grundton drehen → Maske absoluter Tonklassen (Bit 0 = C)
inline uint16_t skalaAuf(int skala, int grundton) {
	skala = std::max(0, std::min(SKALA_COUNT - 1, skala));
	grundton = ((grundton % 12) + 12) % 12;
	uint32_t m = SKALA_MASK[skala];
	uint32_t r = ((m << grundton) | (m >> (12 - grundton))) & 0xFFF;
	return (uint16_t) r;
}

// Nächster erlaubter Halbton zu `volts` (1 V/Okt, 0 V = C4). Gleichstand → tiefer. Leere Maske → unverändert.
inline float quantize(float volts, uint16_t mask) {
	mask &= 0xFFF;
	if (!mask) return volts;
	float s = volts * 12.f;
	int base = (int) std::floor(s);
	int best = 0;
	float bestDist = 1e9f;
	for (int n = base - 12; n <= base + 13; n++) {
		int pc = ((n % 12) + 12) % 12;
		if (!(mask & (1 << pc))) continue;
		float d = std::fabs((float) n - s);
		if (d < bestDist - 1e-6f) {
			bestDist = d;
			best = n;
		}
	}
	return best / 12.f;
}

// Notenname zu Volt (für Anzeigen), z. B. 0 V → "C4"
inline void noteName(float volts, char* buf, int len) {
	int n = (int) std::round(volts * 12.f) + 48;
	int oct = (int) std::floor(n / 12.0);
	int pc = ((n % 12) + 12) % 12;
	std::snprintf(buf, len, "%s%d", NOTE_NAME[pc], oct);
}

} // namespace clee
