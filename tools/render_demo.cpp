// Hörprobe ohne Rack: rechnet den Demo-Patch „Takt und Schritte“ mit denselben Klangkernen nach
// und schreibt eine WAV-Datei. Werte wie in tools/gen_demo.py. Kabel ohne 1-Sample-Verzögerung (hörbar gleich).
// Bauen + starten:  g++ -std=c++11 -O2 -o /tmp/render tools/render_demo.cpp && /tmp/render demo.wav 32
#include "../src/dsp/clee_dsp.hpp"
#include "../src/dsp/clee_zeit.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace clee;

int main(int argc, char** argv) {
	const char* out = argc > 1 ? argv[1] : "takt_und_schritte.wav";
	float seconds = argc > 2 ? (float) std::atof(argv[2]) : 32.f;
	const float SR = 48000.f, dt = 1.f / SR;

	// Takt: 104 BPM, Swing 0,35, Ausgang 1 = ×2 (Achtel)
	TaktCore takt;
	const float bpm = 104.f, swing = 0.35f;
	// Schritte
	SchritteCore seq;
	const float melodie[8] = {0.0f, 0.25f, 0.30f, 0.125f, 0.42f, 0.30f, 0.60f, 0.21f};
	const int gates[8] = {1, 1, 0, 1, 1, 0, 1, 1};
	const float bereich = 2.f;
	Schmitt seqClock, seqReset;
	// Leiter: A-Moll-Pentatonik
	uint16_t mask = skalaAuf(6, 9);
	// Welle: folgt dem Viertel-Takt, Knopf -3 → ÷3
	WelleCore welle;
	TaktFolger folger;
	Schmitt welleClock;
	int wr = (int) std::round((-3.f + 7.f) / 12.f * (RATIO_COUNT - 1));
	// Ton, Sieb, Bogen, Pegel
	ToneOsc ton;
	Filter sieb;
	Adsr bogen;
	Schmitt bogenGate;

	takt.reset();  // Start beginnt bei Schlag 1 (wie im Modul)
	bool resetOut = true;  // RESET-Ausgang feuert beim Start
	float resetTimer = 1e-3f;

	std::vector<int16_t> pcm;
	int n = (int) (SR * seconds);
	pcm.reserve(n);
	float peak = 0.f;
	std::vector<float> buf(n);
	for (int i = 0; i < n; i++) {
		// --- Takt
		float vAchtel = takt.gate(RATIO_MUL[7], RATIO_DIV[7], swing) ? 10.f : 0.f;
		float vViertel = takt.gate(1, 1, swing) ? 10.f : 0.f;
		float vReset = resetOut ? 10.f : 0.f;
		takt.advance(dt, bpm);
		if (resetTimer > 0.f) {
			resetTimer -= dt;
			if (resetTimer <= 0.f) resetOut = false;
		}
		// --- Schritte
		if (seqReset.process(vReset)) seq.reset();
		if (seqClock.process(vAchtel)) seq.clock(8, SchritteCore::VOR);
		int s = seq.shown(8, 0);
		float cv = melodie[s] * bereich;
		float gate = (gates[s] && vAchtel >= 1.f && !seq.armed) ? 10.f : 0.f;
		// --- Leiter
		float pitch = quantize(cv, mask);
		// --- Welle (TAKT = Viertel)
		bool edge = welleClock.process(vViertel);
		if (folger.process(dt, edge, RATIO_DIV[wr])) welle.phase = 0.f;
		welle.process(folger.freq() * RATIO_MUL[wr] / RATIO_DIV[wr], dt);
		float vWelle = 5.f * welle.morph(0.f);
		// --- Ton: FREQ -1, FORM 1,6, FORM-CV-Tiefe 0,5
		float f = FREQ_C4_HZ * std::pow(2.f, -1.f + pitch);
		ton.process(f, SR, 0.5f, false);
		float vTon = 5.f * ton.morph(1.6f + 0.5f * vWelle * 0.3f);
		// --- Bogen: A 0,05 D 0,35 S 0,25 R 0,35
		bogenGate.process(gate);
		bogen.process(bogenGate.high, false, false, false, Adsr::timeFromKnob(0.05f), Adsr::timeFromKnob(0.35f), 0.25f,
		              Adsr::timeFromKnob(0.35f), SR);
		float vHuelle = 10.f * bogen.env;
		// --- Sieb: FREQ 0,38 RESO 0,45 DRIVE 0,25 TP24, FM-Tiefe 0,4, V/OKT = Leiter
		float fp = pitch + 0.4f * vHuelle;
		float fc = 20.f * std::pow(1000.f, 0.38f) * std::pow(2.f, clampf(fp, -10.f, 10.f));
		float vSieb = 5.f * sieb.process(vTon / 5.f, fc, SR, 0.45f, 0.25f, 0);
		// --- Pegel: Kanal 1 voll, CV = Hülle, Summe 0,7²
		float vMix = clampf(vSieb * vcaGain(1.f, vHuelle) * 1.f, -12.f, 12.f);
		buf[i] = vMix / 10.f;  // ±10 V = Vollaussteuerung (wie Rack-Audio-Modul: ±10 V → ±1)
		peak = std::max(peak, std::fabs(buf[i]));
	}
	for (int i = 0; i < n; i++) {
		// sanftes Ein-/Ausblenden 20 ms gegen Knackser am Dateiende
		float fade = std::min(1.f, std::min(i, n - 1 - i) / (0.02f * SR));
		pcm.push_back((int16_t) std::lround(clampf(buf[i] * fade, -1.f, 1.f) * 32767.f));
	}

	FILE* fp = std::fopen(out, "wb");
	if (!fp) return 1;
	uint32_t dataBytes = (uint32_t) pcm.size() * 2, sr = (uint32_t) SR, byteRate = sr * 2;
	uint32_t riffSize = 36 + dataBytes, fmtSize = 16;
	uint16_t fmt = 1, ch = 1, align = 2, bits = 16;
	std::fwrite("RIFF", 1, 4, fp);
	std::fwrite(&riffSize, 4, 1, fp);
	std::fwrite("WAVEfmt ", 1, 8, fp);
	std::fwrite(&fmtSize, 4, 1, fp);
	std::fwrite(&fmt, 2, 1, fp);
	std::fwrite(&ch, 2, 1, fp);
	std::fwrite(&sr, 4, 1, fp);
	std::fwrite(&byteRate, 4, 1, fp);
	std::fwrite(&align, 2, 1, fp);
	std::fwrite(&bits, 2, 1, fp);
	std::fwrite("data", 1, 4, fp);
	std::fwrite(&dataBytes, 4, 1, fp);
	std::fwrite(pcm.data(), 2, pcm.size(), fp);
	std::fclose(fp);
	std::printf("%s: %.1f s, Spitze %.2f (%.1f dBFS)\n", out, seconds, peak, 20.f * std::log10(std::max(peak, 1e-6f)));
	return 0;
}
