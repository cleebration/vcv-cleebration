// Hörprobe ohne Rack: rechnet den Demo-Patch „Tango-Quartett“ (Stufe 4) mit denselben Klangkernen nach (stereo).
// START nach 0,5 s, Ende von selbst (Dirigent ENDE) + 4 s Ausklang (Hall). Werte wie in tools/gen_demo.py.
// Bauen + starten:  g++ -std=c++11 -O2 -o /tmp/quartett tools/render_quartett.cpp && /tmp/quartett quartett.wav
#include "../src/dsp/clee_dsp.hpp"
#include "../src/dsp/clee_klang.hpp"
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
	const char* out = argc > 1 ? argv[1] : "quartett.wav";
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
	// Stimmen: Balg (Melodie, Bandoneon 8', Okt -1), Balg (Akkorde, Bandoneon 8'+16'), Saite (Kontrabass, Okt -3)
	BalgStimme balgMel, balgAkk[4];
	SaiteStimme saite;
	saite.init(SR);
	Schmitt zupf;
	EchoKern echo;
	echo.init(SR, 4.2f);
	RaumKern raum;
	raum.init(SR);
	TaktFolger echoTakt;
	Schmitt echoClk;
	double sM = 0, sA = 0, sB = 0;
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
		// --- Balg Melodie
		float yMel = balgMel.process(FREQ_C4_HZ * std::pow(2.f, melV - 1.f), gateMel >= 1.f, 0.85f, 0, 0.f, 0.6f, 0.3f, 0.5f, SR);
		float outMel = 5.f * yMel;
		// --- Balg Akkorde (polyfon, Summe / Wurzel der Stimmenzahl)
		float sAkk = 0.f;
		for (int v = 0; v < ak.n; v++)
			sAkk += balgAkk[v].process(FREQ_C4_HZ * std::pow(2.f, ak.ton[v] / 12.f), gateAkk >= 1.f, 0.7f, 1, 0.f, 0.4f, 0.15f, 0.6f, SR);
		float outAkk = 5.f * sAkk / std::sqrt((float) ak.n);
		// --- Saite (Kontrabass): ZUPFEN = Tango BASS
		float fBass = FREQ_C4_HZ * std::pow(2.f, -3.f + grund / 12.f);
		if (zupf.process(gateBass)) saite.zupfen(fBass, 0.35f, 0.18f, 1.f, SR);
		float outBass = 5.f * saite.process(fBass, 0.35f, 0.35f, 0.f, 0.6f, SR);
		// --- Pegel (CV offen = voll), Master 1
		float mix = 1.0f * (outMel * vcaGain(0.85f, 10.f) + outAkk * vcaGain(0.75f, 10.f) + outBass * vcaGain(1.0f, 10.f));
		sM += outMel * outMel * 0.52f; sA += outAkk * outAkk * 0.32f; sB += outBass * outBass;
		mix = clampf(mix, -12.f, 12.f);
		// --- Echo: Takt (Viertel), 1/8 punktiert, Wiederholung 0,3, Farbe 0,4, Mischung 0,18, Ping-Pong
		echoTakt.process(dt, echoClk.process(takt.gate(1, 1, 0.f) ? 10.f : 0.f), 1);
		float sek = echoTakt.period > 0.f ? echoTakt.period * 0.75f : 0.39f;
		float inE = mix / 5.f, wl, wr;
		echo.process(inE, inE, sek, 0.3f, 0.4f, true, SR, wl, wr);
		float eL = inE * 0.82f + wl * 0.18f, eR = inE * 0.82f + wr * 0.18f;
		// --- Raum: Größe 0,6, Nachhall 0,5, Dämpfung 0,45, Vorzeit 0,1, Breite 1, Mischung 0,25
		float rl, rr;
		raum.process(eL, eR, 0.6f, 0.5f, 0.45f, 0.1f, 1.f, rl, rr);
		float oL = 5.f * (eL * 0.75f + rl * 0.25f), oR = 5.f * (eR * 0.75f + rr * 0.25f);
		float s = clampf(oL, -12.f, 12.f) / 10.f, s2 = clampf(oR, -12.f, 12.f) / 10.f;
		L.push_back(s);
		R.push_back(s2);
		peak = std::max(peak, std::max(std::fabs(s), std::fabs(s2)));
		t = (float) (L.size() / (double) SR);  // aus der Sample-Zahl, nicht aufsummiert (float-Genauigkeit)
		if (ended) {
			nachEnde += dt;
			if (nachEnde > 4.f) break;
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
	double n = (double) L.size();
	std::printf("Anteile (RMS V im Mix): Melodie %.2f, Akkorde %.2f, Bass %.2f\n", std::sqrt(sM / n), std::sqrt(sA / n), std::sqrt(sB / n));
	return ended ? 0 : 1;
}
