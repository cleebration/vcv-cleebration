// cleebration Rack – Familie „Werk“ (Stufe 3): Tango, Zufall, Akkord, Dirigent.
// Kern ohne Rack-Abhängigkeit (testbar mit tests/test_dsp.cpp).
// Gemeinsame Regel: Reset „scharf stellen“ – der nächste Takt spielt Schritt 1 (wie Schritte).
#pragma once
#include "clee_zeit.hpp"
#include <algorithm>
#include <cstring>
#include <initializer_list>

namespace clee {

// ---------------------------------------------------------------- Tango (Rhythmen)
// Muster in 16teln. Spuren: 0 BASS, 1 AKZENT (Marcato), 2 AKKORD, 3 FÜLL (Arrastre/Verzierung)
static const int TANGO_SPUREN = 4;
static const int TANGO_MUSTER = 7;
struct TangoMuster {
	const char* name;
	int len;            // 16 = 4/4, 12 = 3/4
	uint16_t spur[TANGO_SPUREN];
};
#define B(...) bits({__VA_ARGS__})
inline uint16_t bits(std::initializer_list<int> l) {
	uint16_t m = 0;
	for (int i : l) m |= (uint16_t) (1u << i);
	return m;
}
inline const TangoMuster& tangoMuster(int i) {
	static const TangoMuster M[TANGO_MUSTER] = {
	    {"Marcato in 4", 16, {B(0, 8), B(0, 4, 8, 12), B(0, 4, 8, 12), B(7, 15)}},
	    {"Marcato in 2", 16, {B(0, 8), B(0, 8), B(0, 4, 8, 12), B(14)}},
	    {"Síncopa", 16, {B(0, 6), B(0, 6, 12), B(0, 6, 12), B(14, 15)}},
	    {"3-3-2 (Habanera)", 16, {B(0, 6, 12), B(0, 6, 12), B(0, 4, 6, 12), B(10, 14)}},
	    {"Milonga (Traspié)", 16, {B(0, 6, 8, 12), B(0, 6, 12), B(0, 4, 6, 8, 12), B(2, 10)}},
	    {"Vals (3/4)", 12, {B(0), B(0), B(4, 8), B(10)}},
	    {"Yumba (Arrastre)", 16, {B(0, 8), B(0, 8), B(4, 12), B(6, 7, 14, 15)}},
	};
	return M[std::max(0, std::min(TANGO_MUSTER - 1, i))];
}
#undef B

struct TangoCore {
	int step = 0;
	bool armed = true;
	Rng rng;
	bool hit[TANGO_SPUREN] = {};  // Treffer im aktuellen Schritt
	float staerke = 0.f;          // 0..1 (Akzent 1, Akkord 0,6, Verzierung 0,3)

	void reset() { armed = true; }

	// Takt-Flanke (16tel). variation 0..1 = Wahrscheinlichkeit für Zusatz-Verzierungen. Gibt true zurück am Taktende (ENDE).
	bool clock(int muster, float variation) {
		const TangoMuster& m = tangoMuster(muster);
		bool ende = false;
		if (armed) {
			armed = false;
			step = 0;
		}
		else {
			step++;
			if (step >= m.len) {
				step = 0;
				ende = true;
			}
		}
		if (step >= m.len) step = 0;
		for (int s = 0; s < TANGO_SPUREN; s++) hit[s] = (m.spur[s] >> step) & 1;
		variation = clampf(variation, 0.f, 1.f);
		float r1 = (rng.next() & 0xFFFF) / 65536.f, r2 = (rng.next() & 0xFFFF) / 65536.f;
		// Verzierungen auf freien Achteln, vorgezogene Akkorde auf freien 16teln
		bool frei = !hit[1] && !hit[2];
		if (frei && (step % 2 == 0) && r1 < variation * 0.5f) hit[3] = true;
		if (frei && (step % 2 == 1) && r2 < variation * 0.15f) hit[2] = true;
		if (hit[1]) staerke = 1.f;
		else if (hit[2]) staerke = 0.6f;
		else if (hit[3]) staerke = 0.3f;
		return ende;
	}
};

// ---------------------------------------------------------------- Zufall (Melodie)
// Wie eine „Turing-Maschine“: eine Schleife von LÄNGE Tönen; HALTEN = 1 → Schleife bleibt, 0 → jeder Ton neu.
struct ZufallCore {
	static const int MAX = 16;
	int deg[MAX];      // Tonleiterstufe (0 = Grundton, zählt über Oktaven)
	float wurf[MAX];   // Zufallswert für die Gate-Entscheidung (gegen DICHTE)
	int step = 0;
	bool armed = true;
	Rng rng;

	ZufallCore() {
		rng.s = 0x2545F491u;
		for (int i = 0; i < MAX; i++) {
			deg[i] = 0;
			wurf[i] = 0.f;
		}
		neu(7, 2, 0.3f);
	}
	float rnd() { return (rng.next() & 0xFFFFFF) / 16777216.f; }

	// neue Stufe von `prev` aus: kleine Schritte bei SPRUNG 0, weite Sprünge bei 1
	int neueStufe(int prev, int stufenJeOktave, int oktaven, float sprung) {
		int maxD = std::max(1, (int) std::round(1 + sprung * (stufenJeOktave * 1.5f - 1)));
		int d = (int) std::floor(rnd() * (2 * maxD + 1)) - maxD;
		int top = std::max(1, stufenJeOktave * oktaven);
		int n = prev + d;
		// an den Rändern zurückspiegeln
		if (n < 0) n = -n;
		if (n > top) n = 2 * top - n;
		return std::max(0, std::min(top, n));
	}
	void neu(int stufenJeOktave, int oktaven, float sprung) {
		int p = 0;
		for (int i = 0; i < MAX; i++) {
			p = neueStufe(p, stufenJeOktave, oktaven, sprung);
			deg[i] = p;
			wurf[i] = rnd();
		}
		deg[0] = 0;  // Schleife beginnt auf dem Grundton
	}
	void reset() { armed = true; }

	// Takt-Flanke
	void clock(int len, float halten, int stufenJeOktave, int oktaven, float sprung) {
		len = std::max(1, std::min(MAX, len));
		if (armed) {
			armed = false;
			step = 0;
		}
		else
			step = (step + 1) % len;
		if (step >= len) step = 0;
		if (rnd() >= clampf(halten, 0.f, 1.f)) {
			int prev = deg[(step + len - 1) % len];
			deg[step] = neueStufe(prev, stufenJeOktave, oktaven, sprung);
			wurf[step] = rnd();
		}
		int top = stufenJeOktave * oktaven;
		if (deg[step] > top) deg[step] = top;
	}
};

// Tonleiter ab Grundton als Liste von Halbtönen (0..11), z. B. A-Moll-Pentatonik → {0,3,5,7,10}
inline int skalaListe(int skala, int* out) {
	uint16_t m = SKALA_MASK[std::max(0, std::min(SKALA_COUNT - 1, skala))];
	int n = 0;
	for (int i = 0; i < 12; i++)
		if (m & (1 << i)) out[n++] = i;
	return n;
}
// Stufe → Volt (0 V = C4); Grundton 0..11
inline float stufeVolt(int stufe, int skala, int grundton) {
	int l[12];
	int n = skalaListe(skala, l);
	int okt = (int) std::floor((double) stufe / n);
	int idx = stufe - okt * n;
	return (grundton + l[idx] + 12 * okt) / 12.f;
}

// ---------------------------------------------------------------- Akkord
static const int AKKORD_TYPEN = 10;
static const char* const AKKORD_NAME[AKKORD_TYPEN] = {"Dur", "Moll", "7 (Dominant)", "maj7", "m7",
                                                      "vermindert", "sus4", "m7♭5 (halbvermindert)", "6", "m6"};
static const int AKKORD_TON[AKKORD_TYPEN][4] = {
    {0, 4, 7, 12}, {0, 3, 7, 12}, {0, 4, 7, 10}, {0, 4, 7, 11}, {0, 3, 7, 10},
    {0, 3, 6, 9},  {0, 5, 7, 12}, {0, 3, 6, 10}, {0, 4, 7, 9},  {0, 3, 7, 9}};
static const int DUR_LEITER[7] = {0, 2, 4, 5, 7, 9, 11};
static const int MOLL_LEITER[7] = {0, 2, 3, 5, 7, 8, 11};  // harmonisch Moll (V7 im Tango)

struct AkkordTone {
	int n = 3;
	int ton[4] = {};  // Halbtöne relativ zu C4, aufsteigend
	int bass = 0;     // Grundton (für den Bass)
};

// kleine Sortierung für bis zu 4 Töne (ohne std::sort – vermeidet Fehlwarnungen bei festen Feldern)
inline void sortiere(AkkordTone& a) {
	for (int i = 1; i < a.n; i++)
		for (int j = i; j > 0 && a.ton[j - 1] > a.ton[j]; j--) std::swap(a.ton[j - 1], a.ton[j]);
}

// Stimmen aus Halbton-Liste: Umkehrung (0..3) und weite Lage
inline void stimmen(AkkordTone& a, int umkehrung, bool weit) {
	sortiere(a);
	umkehrung = std::max(0, std::min(a.n - 1, umkehrung));
	for (int i = 0; i < umkehrung; i++) {
		a.ton[0] += 12;
		sortiere(a);
	}
	if (weit) {
		// Drop-2: zweithöchste Stimme eine Oktave tiefer
		if (a.n >= 3) a.ton[a.n - 2] -= 12;
		sortiere(a);
	}
}

// Akkord aus Typ: Grundton in Halbtönen (relativ C4)
inline AkkordTone akkordTyp(int grund, int typ, int stimmenZahl, int umkehrung, bool weit) {
	AkkordTone a;
	typ = std::max(0, std::min(AKKORD_TYPEN - 1, typ));
	a.n = stimmenZahl >= 4 ? 4 : 3;
	for (int i = 0; i < a.n; i++) a.ton[i] = grund + AKKORD_TON[typ][i];
	a.bass = grund;
	stimmen(a, umkehrung, weit);
	return a;
}

// Diatonischer Akkord: Grundton wird auf die Tonart gerundet, Terzen aus der Leiter geschichtet
inline AkkordTone akkordDiatonisch(int grund, int tonart, bool moll, int stimmenZahl, int umkehrung, bool weit) {
	const int* L = moll ? MOLL_LEITER : DUR_LEITER;
	int rel = grund - tonart;
	int okt = (int) std::floor(rel / 12.0);
	int pc = rel - okt * 12;
	int stufe = 0;
	for (int i = 0; i < 7; i++)
		if (L[i] <= pc) stufe = i;  // nicht in der Leiter → nächste Stufe darunter
	AkkordTone a;
	a.n = stimmenZahl >= 4 ? 4 : 3;
	for (int k = 0; k < a.n; k++) {
		int s = stufe + 2 * k;
		a.ton[k] = tonart + 12 * okt + L[s % 7] + 12 * (s / 7);
	}
	a.bass = a.ton[0];
	stimmen(a, umkehrung, weit);
	return a;
}

// ---------------------------------------------------------------- Dirigent (ein Trigger → ganzes Stück)
static const int FORM_ZAHL = 5;
static const char* const FORM_NAME[FORM_ZAHL] = {"A A B A", "A B A B", "A A B B", "A B C A", "A B A B C B"};
static const char* const FORM_TEILE[FORM_ZAHL] = {"AABA", "ABAB", "AABB", "ABCA", "ABABCB"};
static const int PROG_ZAHL = 5;
struct Progression {
	const char* name;
	bool moll;
	int teil[3][4];  // je Teil A/B/C vier Akkord-Grundtöne in Halbtönen über der Tonart
};
inline const Progression& progression(int i) {
	static const Progression P[PROG_ZAHL] = {
	    {"Tango (Moll)", true, {{0, 0, 5, 7}, {5, 5, 0, 7}, {8, 5, 7, 0}}},
	    {"Milonga (Dur)", false, {{0, 0, 7, 7}, {5, 5, 0, 7}, {9, 2, 7, 0}}},
	    {"Vals (Dur)", false, {{0, 5, 7, 0}, {9, 2, 7, 0}, {5, 0, 7, 0}}},
	    {"Pop (Dur)", false, {{0, 7, 9, 5}, {9, 5, 0, 7}, {5, 7, 4, 9}}},
	    {"Blues (Dur)", false, {{0, 5, 0, 0}, {5, 5, 0, 0}, {7, 5, 0, 7}}},
	};
	return P[std::max(0, std::min(PROG_ZAHL - 1, i))];
}
static const int TAKTE_WAHL[3] = {2, 4, 8};
static const int DURCHLAUF_WAHL[5] = {1, 2, 3, 4, 0};  // 0 = endlos

struct DirigentCore {
	bool running = false;
	bool armed = false;
	int step = 0, bar = 0, teil = 0, durchlauf = 0;
	// Ereignisse des letzten clock()-Aufrufs
	bool evTakt = false, evTeil = false, evEnde = false;

	void start() {
		running = true;
		armed = true;
		step = bar = teil = durchlauf = 0;
	}
	void stopp() {
		running = false;
		armed = false;
	}

	// Takt-Flanke (16tel). Gibt false zurück, wenn die Flanke nicht gezählt wurde (läuft nicht).
	bool clock(int form, int takte, int durchlaeufe, int stepsJeTakt) {
		evTakt = evTeil = evEnde = false;
		if (!running) return false;
		int teile = (int) std::strlen(FORM_TEILE[std::max(0, std::min(FORM_ZAHL - 1, form))]);
		if (armed) {
			armed = false;
			step = bar = teil = durchlauf = 0;
			evTakt = evTeil = true;
			return true;
		}
		step++;
		if (step >= stepsJeTakt) {
			step = 0;
			bar++;
			evTakt = true;
			if (bar >= takte) {
				bar = 0;
				teil++;
				evTeil = true;
				if (teil >= teile) {
					teil = 0;
					durchlauf++;
					if (durchlaeufe > 0 && durchlauf >= durchlaeufe) {
						running = false;
						evEnde = true;
						evTakt = evTeil = false;
						return false;  // diese Flanke gehört nicht mehr zum Stück
					}
				}
			}
		}
		return true;
	}

	int teilBuchstabe(int form) const {
		const char* f = FORM_TEILE[std::max(0, std::min(FORM_ZAHL - 1, form))];
		int n = (int) std::strlen(f);
		return f[std::min(teil, n - 1)] - 'A';
	}
	bool letzterTakt(int form, int takte, int durchlaeufe) const {
		int teile = (int) std::strlen(FORM_TEILE[std::max(0, std::min(FORM_ZAHL - 1, form))]);
		return durchlaeufe > 0 && durchlauf == durchlaeufe - 1 && teil == teile - 1 && bar == takte - 1;
	}
	// Akkord-Grundton in Halbtönen über der Tonart; im letzten Takt immer die Tonika
	int akkord(int form, int prog, int takte, int durchlaeufe, int stepsJeTakt) const {
		if (letzterTakt(form, takte, durchlaeufe)) return 0;
		const Progression& p = progression(prog);
		double pos = (bar + (double) step / stepsJeTakt) * 4.0 / takte;  // 0..4 über den Teil
		int i = std::max(0, std::min(3, (int) std::floor(pos)));
		return p.teil[teilBuchstabe(form)][i];
	}
	// Intensität 0..1: A ruhig, B mehr, C am meisten; steigt über das Stück; letzter Takt klingt aus
	float intensitaet(int form, int takte, int durchlaeufe, int stepsJeTakt) const {
		if (!running) return 0.f;
		const float basis[3] = {0.5f, 0.8f, 1.f};
		float b = basis[std::max(0, std::min(2, teilBuchstabe(form)))];
		int teile = (int) std::strlen(FORM_TEILE[std::max(0, std::min(FORM_ZAHL - 1, form))]);
		float fortschritt = 0.f;
		if (durchlaeufe > 0) {
			float gesamt = (float) durchlaeufe * teile * takte;
			fortschritt = ((durchlauf * teile + teil) * takte + bar) / std::max(1.f, gesamt - 1.f);
		}
		float v = b * (0.65f + 0.35f * clampf(fortschritt, 0.f, 1.f));
		if (letzterTakt(form, takte, durchlaeufe)) v *= 1.f - 0.7f * (float) step / stepsJeTakt;
		return clampf(v, 0.f, 1.f);
	}
};

} // namespace clee
