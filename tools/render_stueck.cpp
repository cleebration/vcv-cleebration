// Hörprobe ohne Rack: rechnet den Demo-Patch „Ein Trigger – ein Stück“ (Stufe 3) mit denselben Klangkernen nach.
// START nach 0,5 s, Ende von selbst (Dirigent ENDE) + 2,5 s Ausklang. Werte wie in tools/gen_demo.py.
// Bauen + starten:  g++ -std=c++11 -O2 -o /tmp/stueck tools/render_stueck.cpp && /tmp/stueck stueck.wav
#include "../src/dsp/clee_dsp.hpp"
#include "../src/dsp/clee_werk.hpp"
#include <cstdint>
#include <cstdio>
#include <vector>

using namespace clee;

static void wav(const char* name, const std::vector<float>& l, const std::vector<float>& r, float sr) {
	FILE* f = std::fopen(name, "wb");
	uint32_t n = (uint32_t) l.size(), data = n * 4, riff = 36 + data, fmtSize = 16, srate = (uint32_t) sr, br = srate * 4;
	uint16_t fmt = 1, ch = 2, align = 4, bits = 16;
	std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f);
	std::fwrite(&fmtSize, 4, 1, f); std::fwrite(&fmt, 2, 1, f); std::fwrite(&ch, 2, 1, f); std::fwrite(&srate, 4, 1, f);
	std::fwrite(&br, 4, 1, f); std::fwrite(&align, 2, 1, f); std::fwrite(&bits, 2, 1, f);
	std::fwrite("data", 1, 4, f); std::fwrite(&data, 4, 1, f);
	for (uint32_t i = 0; i < n; i++) {
		int16_t a = (int16_t) std::lround(clampf(l[i], -1.f, 1.f) * 32767.f), b = (int16_t) std::lround(clampf(r[i], -1.f, 1.f) * 32767.f);
		std::fwrite(&a, 2, 1, f); std::fwrite(&b, 2, 1, f);
	}
	std::fclose(f);
}

int main(int argc, char** argv) {
	const char* out = argc > 1 ? argv[1] : "stueck.wav";
	const float SR = 48000.f, dt = 1.f / SR;
	// Takt: 116 BPM, Ausgang 1 = ×4 (16tel)
	TaktCore takt;
	takt.reset();
	// Dirigent: A A B A, Tango (Moll), a-Moll, 4 Takte, 2 Durchläufe, 4/4
	DirigentCore dir;
	const int FORM = 0, PROG = 0, TONART = 9, TAKTE = 4, DURCH = 2, STEPS = 16;
	Schmitt dClock;
	bool pulseCounted = false;
	float resetTimer = 0.f;
	// Tango: Marcato in 4, Variation 0,25
	TangoCore tango;
	Schmitt tClock, tReset;
	// Zufall: Halten 0,85, Sprung 0,3, Dichte 0 + Intensität, Länge 8, 2 Oktaven, harmonisch Moll, A
	ZufallCore zuf;
	Schmitt zClock, zReset;
	bool zGate = false;
	int zl[12];
	const int ZSK = 3, ZROOT = 9;
	int zn = skalaListe(ZSK, zl);
	// Stimmen
	ToneOsc tonAkk[4], tonMel, tonBass;
	Filter sieb[4];
	Adsr bAkk, bMel, bBass;
	Schmitt gAkk, gMel, gBass;

	std::vector<float> L, R;
	bool started = false, ended = false;
	float t = 0.f, nachEnde = 0.f;
	float peak = 0.f;
	while (t < 300.f) {
		// --- Takt
		float vClk = takt.gate(RATIO_MUL[9], RATIO_DIV[9], 0.f) ? 10.f : 0.f;
		takt.advance(dt, 116.f);
		// --- Dirigent
		if (!started && t >= 0.5f) {
			dir.start();
			started = true;
			resetTimer = 1e-3f;
		}
		bool high = vClk >= 1.f;
		if (dClock.process(vClk)) {
			pulseCounted = dir.clock(FORM, TAKTE, DURCH, STEPS);
			if (dir.evEnde) ended = true;
		}
		if (!high) pulseCounted = false;
		float dClkOut = dir.running && pulseCounted && high ? 10.f : 0.f;
		float dReset = resetTimer > 0.f ? 10.f : 0.f;
		resetTimer -= dt;
		int grund = TONART + dir.akkord(FORM, PROG, TAKTE, DURCH, STEPS);
		bool moll = progression(PROG).moll;
		float intens = 10.f * dir.intensitaet(FORM, TAKTE, DURCH, STEPS);
		// --- Tango
		if (tReset.process(dReset)) tango.reset();
		if (tClock.process(dClkOut)) tango.clock(0, 0.25f);
		bool tSpielt = !tango.armed && dClkOut >= 1.f;
		float gateBass = tSpielt && tango.hit[0] ? 10.f : 0.f;
		float gateAkk = tSpielt && tango.hit[2] ? 10.f : 0.f;
		// --- Zufall
		if (zReset.process(dReset)) zuf.reset();
		float dichte = clampf(0.f + intens / 10.f, 0.f, 1.f);
		if (zClock.process(dClkOut)) {
			zuf.clock(8, 0.85f, zn, 2, 0.3f);
			zGate = zuf.wurf[zuf.step] < dichte;
		}
		float melV = stufeVolt(std::min(zuf.deg[zuf.step], zn * 2), ZSK, ZROOT);
		float gateMel = zGate && !zuf.armed && dClkOut >= 1.f ? 10.f : 0.f;
		// --- Akkord: Tonart folgen, 4 Töne, 1. Umkehrung
		AkkordTone ak = akkordDiatonisch(grund, TONART, moll, 4, 1, false);
		// --- Hüllkurven
		gAkk.process(gateAkk); gMel.process(gateMel); gBass.process(gateBass);
		bAkk.process(gAkk.high, false, false, false, Adsr::timeFromKnob(0.06f), Adsr::timeFromKnob(0.3f), 0.25f, Adsr::timeFromKnob(0.3f), SR);
		bMel.process(gMel.high, false, false, false, Adsr::timeFromKnob(0.03f), Adsr::timeFromKnob(0.3f), 0.4f, Adsr::timeFromKnob(0.3f), SR);
		bBass.process(gBass.high, false, false, false, Adsr::timeFromKnob(0.01f), Adsr::timeFromKnob(0.35f), 0.3f, Adsr::timeFromKnob(0.2f), SR);
		float eAkk = 10.f * bAkk.env, eMel = 10.f * bMel.env, eBass = 10.f * bBass.env;
		// --- Akkord-Stimme: Ton (FREQ -1, FORM 2) → Sieb (0,45, Reso 0,2, Drive 0,1, FM 0,3) → Pegel 2 (0,6)
		float ch2[4] = {};
		for (int v = 0; v < ak.n; v++) {
			float pitch = ak.ton[v] / 12.f;
			tonAkk[v].process(FREQ_C4_HZ * std::pow(2.f, -1.f + pitch), SR, 0.5f, false);
			float x = 5.f * tonAkk[v].morph(2.0f);
			float fc = 20.f * std::pow(1000.f, 0.45f) * std::pow(2.f, clampf(0.3f * eAkk, -10.f, 10.f));
			ch2[v] = 5.f * sieb[v].process(x / 5.f, fc, SR, 0.2f, 0.1f, 0) * vcaGain(0.6f, eAkk);
		}
		// --- Melodie: Ton (FREQ 0, FORM 0,8) DREI → Pegel 1 (0,8)
		tonMel.process(FREQ_C4_HZ * std::pow(2.f, melV), SR, 0.5f, false);
		float ch1 = 5.f * tonMel.tri * vcaGain(0.8f, eMel);
		// --- Bass: Ton (FREQ -2) DREI ← Dirigent GRUND → Pegel 3 (0,9)
		tonBass.process(FREQ_C4_HZ * std::pow(2.f, -2.f + grund / 12.f), SR, 0.5f, false);
		float ch3 = 5.f * tonBass.tri * vcaGain(0.9f, eBass);
		// --- Pegel: MIX (polyfon) – Audio summiert die Kanäle; Master 0,8² ; ±10 V = Vollaussteuerung
		float mix = 0.64f * (ch1 + ch3 + ch2[0] + ch2[1] + ch2[2] + ch2[3]);
		float s = clampf(mix, -12.f, 12.f) / 10.f;
		L.push_back(s);
		R.push_back(s);
		peak = std::max(peak, std::fabs(s));
		t = (float) (L.size() / (double) SR);  // aus der Sample-Zahl, nicht aufsummiert (float-Genauigkeit)
		if (ended) {
			nachEnde += dt;
			if (nachEnde > 2.5f) break;
		}
	}
	// Normalisieren nur fürs Anhören (Spitze −1 dBFS), Wert wird gemeldet
	float g = peak > 0.f ? 0.89f / peak : 1.f;
	for (size_t i = 0; i < L.size(); i++) {
		float fade = std::min(1.f, (float) std::min(i, L.size() - 1 - i) / (0.02f * SR));
		L[i] *= g * fade;
		R[i] *= g * fade;
	}
	wav(out, L, R, SR);
	std::printf("%s: %.1f s, Ende nach %.1f s, Spitze im Patch %.2f (%.1f dBFS), Verstärkung %.1f dB\n", out, L.size() / SR, L.size() / SR - nachEnde,
	            peak, 20.f * std::log10(std::max(peak, 1e-6f)), 20.f * std::log10(g));
	(void) 0;
	return ended ? 0 : 1;
}
