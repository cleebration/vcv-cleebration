// cleebration Rack – Familie „Brücke“ (Stufe 5): Mitschnitt (WAV-Aufnahme) und Brücke (Hardware ↔ Rack).
// Kern ohne Rack-Abhängigkeit (testbar mit tests/test_dsp.cpp).
#pragma once
#include "clee_klang.hpp"
#include <cstdio>
#include <string>

namespace clee {

// ---------------------------------------------------------------- WAV-Schreiber (24 Bit PCM, beliebig viele Kanäle)
struct WavSchreiber {
	FILE* f = nullptr;
	uint32_t frames = 0;
	int kanaele = 2;
	uint32_t rate = 48000;

	static void u32(FILE* f, uint32_t v) { std::fwrite(&v, 4, 1, f); }
	static void u16(FILE* f, uint16_t v) { std::fwrite(&v, 2, 1, f); }

	void kopf() {
		uint32_t data = frames * kanaele * 3;
		std::fseek(f, 0, SEEK_SET);
		std::fwrite("RIFF", 1, 4, f);
		u32(f, 36 + data);
		std::fwrite("WAVEfmt ", 1, 8, f);
		u32(f, 16);
		u16(f, 1);  // PCM
		u16(f, (uint16_t) kanaele);
		u32(f, rate);
		u32(f, rate * kanaele * 3);
		u16(f, (uint16_t) (kanaele * 3));
		u16(f, 24);
		std::fwrite("data", 1, 4, f);
		u32(f, data);
	}
	bool oeffnen(const std::string& pfad, float sampleRate, int k = 2) {
		schliessen();
		f = std::fopen(pfad.c_str(), "wb");
		if (!f) return false;
		frames = 0;
		kanaele = k;
		rate = (uint32_t) std::lround(sampleRate);
		kopf();
		return true;
	}
	// verschränkte Samples (±1 = Vollaussteuerung), n = Anzahl Frames
	void schreiben(const float* s, int n) {
		if (!f) return;
		for (int i = 0; i < n * kanaele; i++) {
			int32_t v = (int32_t) std::lround(clampf(s[i], -1.f, 1.f) * 8388607.f);
			unsigned char b[3] = {(unsigned char) (v & 0xFF), (unsigned char) ((v >> 8) & 0xFF), (unsigned char) ((v >> 16) & 0xFF)};
			std::fwrite(b, 1, 3, f);
		}
		frames += n;
	}
	void schliessen() {
		if (!f) return;
		kopf();  // Längen eintragen
		std::fclose(f);
		f = nullptr;
	}
	~WavSchreiber() { schliessen(); }
};

// ---------------------------------------------------------------- Ablauf der Aufnahme (START/STOPP/AUSKLANG)
struct MitschnittAblauf {
	enum Zustand { BEREIT, AUFNAHME, AUSKLANG };
	Zustand z = BEREIT;
	float ausklangRest = 0.f;
	float gateZeit = 0.f;
	bool gateHoch = false;
	// Ereignisse des letzten Schritts
	bool evStart = false, evFertig = false;

	// start: steigende Flanke an START oder Taster; startGate: Pegel an START; stopp: Trigger STOPP oder Taster im Lauf
	void schritt(float dt, bool startFlanke, bool startPegel, bool stopp, float ausklangSek) {
		evStart = evFertig = false;
		if (startFlanke && z != AUFNAHME) {
			z = AUFNAHME;
			evStart = true;
			gateZeit = 0.f;
		}
		if (z == AUFNAHME) {
			if (startPegel) gateZeit += dt;
			// Gate-Betrieb: fällt START nach mehr als 50 ms ab, beginnt der Ausklang
			bool gateEnde = gateHoch && !startPegel && gateZeit > 0.05f;
			if (stopp || gateEnde) {
				z = AUSKLANG;
				ausklangRest = std::max(0.f, ausklangSek);
			}
		}
		else if (z == AUSKLANG) {
			ausklangRest -= dt;
			if (ausklangRest <= 0.f) {
				z = BEREIT;
				evFertig = true;
			}
		}
		gateHoch = startPegel;
	}
	bool nimmtAuf() const { return z != BEREIT; }
};

// ---------------------------------------------------------------- Tonhöhen-Erkennung (YIN auf ca. 24 kHz)
struct Tonhoehe {
	static const int W = 1024;       // Fenster (bei 24 kHz ≈ 43 ms)
	static const int TAU_MAX = 800;  // tiefster Ton ≈ 30 Hz
	float buf[2 * W] = {};
	int pos = 0, seitAnalyse = 0;
	int dez = 2, dezZaehler = 0;
	float lp1 = 0.f, lp2 = 0.f;
	float decSr = 24000.f;
	float freq = 0.f;       // zuletzt erkannte Frequenz (0 = keine)
	float sicherheit = 0.f; // 0..1
	float pegel = 0.f;      // RMS im Fenster
	float d[TAU_MAX + 2] = {};

	void init(float sr) {
		dez = std::max(1, (int) std::lround(sr / 24000.f));
		decSr = sr / dez;
		pos = seitAnalyse = dezZaehler = 0;
		freq = sicherheit = pegel = 0.f;
		for (float& b : buf) b = 0.f;
	}

	// ein Eingangssample; gibt true zurück, wenn gerade neu analysiert wurde
	bool push(float x, float sr) {
		float a = 1.f - std::exp(-2.f * PI_F * std::min(8000.f / sr, 0.45f));
		lp1 += a * (x - lp1);
		lp2 += a * (lp1 - lp2);
		if (++dezZaehler < dez) return false;
		dezZaehler = 0;
		// Ringpuffer doppelt schreiben → zusammenhängendes Fenster ohne Umbruch
		buf[pos] = lp2;
		buf[pos + W] = lp2;
		pos = (pos + 1) % W;
		if (++seitAnalyse < W / 4) return false;
		seitAnalyse = 0;
		analyse();
		return true;
	}

	void analyse() {
		const float* x = buf + pos;  // ältestes Sample zuerst, W Samples
		double e = 0;
		for (int i = 0; i < W; i++) e += x[i] * x[i];
		pegel = (float) std::sqrt(e / W);
		if (pegel < 1e-4f) {
			sicherheit = 0.f;
			return;
		}
		const int N = W - TAU_MAX;  // Integrationslänge
		int tauMin = std::max(2, (int) (decSr / 2000.f));
		d[0] = 1.f;
		double summe = 0;
		int best = -1;
		for (int tau = 1; tau <= TAU_MAX; tau++) {
			double s = 0;
			for (int i = 0; i < N; i++) {
				float df = x[i] - x[i + tau];
				s += df * df;
			}
			summe += s;
			d[tau] = summe > 0 ? (float) (s * tau / summe) : 1.f;
		}
		// erstes Minimum unter der Schwelle
		const float SCHWELLE = 0.15f;
		for (int tau = tauMin; tau < TAU_MAX; tau++) {
			if (d[tau] < SCHWELLE) {
				while (tau + 1 < TAU_MAX && d[tau + 1] < d[tau]) tau++;
				best = tau;
				break;
			}
		}
		if (best < 0) {
			sicherheit = 0.f;
			return;
		}
		float a = d[best - 1], b = d[best], c = d[best + 1];
		float den = a - 2.f * b + c;
		float off = std::fabs(den) > 1e-9f ? 0.5f * (a - c) / den : 0.f;
		freq = decSr / (best + clampf(off, -1.f, 1.f));
		sicherheit = clampf(1.f - b, 0.f, 1.f);
	}
};

// Hz → Volt (1 V/Okt, 0 V = C4 bezogen auf den Stimmton A4)
inline float hzZuVolt(float hz, float a4) { return std::log2(hz / (a4 * std::pow(2.f, -9.f / 12.f))); }

// Auto-Stimmen: Regler zieht KORREKTUR so, dass die Hardware den Soll-Ton trifft
struct AutoStimmen {
	float korr = 0.f;  // Volt
	// soll: Soll-Tonhöhe (V), ist: erkannte Tonhöhe (V); dt Sekunden
	void schritt(float soll, float ist, float dt, float tempo = 1.5f) {
		float fehler = ist - soll;
		if (std::fabs(fehler) > 0.5f) return;  // Oktavfehler der Erkennung nicht nachregeln
		korr -= clampf(tempo * dt, 0.f, 1.f) * fehler;
		korr = clampf(korr, -1.f, 1.f);
	}
};

} // namespace clee
