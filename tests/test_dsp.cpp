// Offline-Tests für den Klangkern. Bauen + starten: make -C tests
#include "../src/dsp/clee_dsp.hpp"
#include "../src/dsp/clee_zeit.hpp"
#include "../src/dsp/clee_werk.hpp"
#include "../src/dsp/clee_klang.hpp"
#include "../src/dsp/clee_bruecke.hpp"
#include <cstring>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

using namespace clee;

static int failures = 0;
static int checks = 0;
#define CHECK(cond, ...)                                  \
	do {                                                  \
		checks++;                                         \
		if (!(cond)) {                                    \
			failures++;                                   \
			std::printf("  FEHLER: " __VA_ARGS__);        \
			std::printf("  (%s:%d)\n", __FILE__, __LINE__); \
		}                                                 \
	} while (0)

static const float SR = 48000.f;

static float rms(const std::vector<float>& v, size_t from = 0) {
	double s = 0;
	for (size_t i = from; i < v.size(); i++) s += v[i] * v[i];
	return (float) std::sqrt(s / (v.size() - from));
}
static bool finiteAll(const std::vector<float>& v, float lim) {
	for (float x : v)
		if (!std::isfinite(x) || std::fabs(x) > lim) return false;
	return true;
}
static int risingZeroCrossings(const std::vector<float>& v) {
	int n = 0;
	for (size_t i = 1; i < v.size(); i++)
		if (v[i - 1] < 0.f && v[i] >= 0.f) n++;
	return n;
}

static void testTon() {
	std::printf("Ton\n");
	// Tonhöhe: 1 V/Okt um C4
	for (float voct : {0.f, 1.f, -1.f, 2.f}) {
		ToneOsc o;
		std::vector<float> s, sw;
		float f = FREQ_C4_HZ * std::pow(2.f, voct);
		for (int i = 0; i < (int) SR; i++) {
			o.process(f, SR, 0.5f, false);
			s.push_back(o.sin);
			sw.push_back(o.saw);
		}
		int zc = risingZeroCrossings(s);
		CHECK(std::abs(zc - f) <= 2, "Sinus %.1f Hz: %d Nulldurchgänge\n", f, zc);
		CHECK(std::fabs(rms(s) - 0.7071f) < 0.01f, "Sinus-RMS %.3f\n", rms(s));
		CHECK(std::fabs(rms(sw) - 0.577f) < 0.03f, "Säge-RMS %.3f\n", rms(sw));
	}
	// Alle Formen begrenzt, keine NaN, auch an den Rändern
	for (float f : {0.f, 1.f, 20.f, 5000.f, 20000.f, 40000.f}) {
		for (float pw : {0.f, 0.03f, 0.5f, 0.97f, 1.f}) {
			ToneOsc o;
			std::vector<float> all;
			for (int i = 0; i < 4800; i++) {
				o.process(f, SR, pw, (i % 333) == 0);
				all.push_back(o.sin);
				all.push_back(o.tri);
				all.push_back(o.saw);
				all.push_back(o.sqr);
				all.push_back(o.morph((i % 300) / 100.f));
			}
			CHECK(finiteAll(all, 2.1f), "Grenzen bei f=%.0f pw=%.2f\n", f, pw);
		}
	}
	// Rechteck ohne Gleichanteil bei schmalem Puls
	{
		ToneOsc o;
		double sum = 0;
		for (int i = 0; i < (int) SR; i++) {
			o.process(440.f, SR, 0.2f, false);
			sum += o.sqr;
		}
		CHECK(std::fabs(sum / SR) < 0.01, "Rechteck-Gleichanteil %.4f\n", sum / SR);
	}
	// Sync setzt Phase zurück → Signal wiederholt sich genau im Sync-Takt
	{
		ToneOsc o;
		std::vector<float> s;
		int period = (int) (SR / 100.f);
		for (int i = 0; i < (int) SR; i++) {
			o.process(330.f, SR, 0.5f, i % period == 0);
			s.push_back(o.saw);
		}
		float maxDiff = 0.f;
		for (size_t i = period; i + period < s.size(); i++) maxDiff = std::max(maxDiff, std::fabs(s[i] - s[i + period]));
		CHECK(maxDiff < 1e-3f, "Sync-Periodizität %.5f\n", maxDiff);
	}
	// Morph-Endpunkte
	{
		ToneOsc o;
		o.process(200.f, SR, 0.5f, false);
		o.process(200.f, SR, 0.5f, false);
		CHECK(o.morph(0.f) == o.sin && o.morph(3.f) == o.sqr && o.morph(2.f) == o.saw, "Morph-Endpunkte\n");
	}
}

static float sineThroughFilter(float freq, float fc, float res, int mode, float drive = 0.f) {
	Filter flt;
	std::vector<float> out;
	for (int i = 0; i < (int) (SR * 0.5f); i++) {
		float x = 0.5f * std::sin(2.f * PI_F * freq * i / SR);
		out.push_back(flt.process(x, fc, SR, res, drive, mode));
	}
	return rms(out, out.size() / 2) / (0.5f * 0.7071f);
}

static void testSieb() {
	std::printf("Sieb\n");
	// Tiefpass 24 dB: Durchlass weit unter fc, starke Dämpfung 3 Oktaven darüber
	float pass = sineThroughFilter(100.f, 1000.f, 0.f, 0);
	float stop = sineThroughFilter(8000.f, 1000.f, 0.f, 0);
	CHECK(pass > 0.7f && pass < 1.3f, "TP24 Durchlass %.3f\n", pass);
	CHECK(stop < 0.01f, "TP24 Sperrbereich %.4f\n", stop);
	// Tiefpass 12 dB
	pass = sineThroughFilter(100.f, 1000.f, 0.f, 1);
	stop = sineThroughFilter(8000.f, 1000.f, 0.f, 1);
	CHECK(pass > 0.9f && pass < 1.1f, "TP12 Durchlass %.3f\n", pass);
	CHECK(stop < 0.03f, "TP12 Sperrbereich %.4f\n", stop);
	// Hochpass
	pass = sineThroughFilter(8000.f, 1000.f, 0.f, 3);
	stop = sineThroughFilter(100.f, 1000.f, 0.f, 3);
	CHECK(pass > 0.9f && pass < 1.1f, "HP Durchlass %.3f\n", pass);
	CHECK(stop < 0.03f, "HP Sperrbereich %.4f\n", stop);
	// Bandpass: Maximum bei fc
	float mid = sineThroughFilter(1000.f, 1000.f, 0.5f, 2);
	float lo = sineThroughFilter(100.f, 1000.f, 0.5f, 2);
	float hi = sineThroughFilter(10000.f, 1000.f, 0.5f, 2);
	CHECK(mid > 3.f * lo && mid > 3.f * hi, "BP mid %.3f lo %.3f hi %.3f\n", mid, lo, hi);
	// Resonanz hebt bei fc an
	float flat = sineThroughFilter(1000.f, 1000.f, 0.f, 0);
	float peak = sineThroughFilter(1000.f, 1000.f, 0.8f, 0);
	CHECK(peak > 1.5f * flat, "TP24 Resonanz %.3f vs %.3f\n", peak, flat);
	// Selbstoszillation bei voller Resonanz (Ladder und SVF), stabil
	for (int mode : {0, 1}) {
		Filter flt;
		std::vector<float> out;
		for (int i = 0; i < (int) SR; i++) {
			float x = (i == 0) ? 0.5f : 0.f;
			out.push_back(flt.process(x, 800.f, SR, 1.f, 0.f, mode));
		}
		CHECK(rms(out, out.size() / 2) > 0.05f, "Selbstoszillation Modus %d: RMS %.4f\n", mode, rms(out, out.size() / 2));
		CHECK(finiteAll(out, 3.f), "Selbstoszillation begrenzt Modus %d\n", mode);
	}
	// Belastungstest: Rauschen, volle Resonanz + Drive, wilde Cutoff-Fahrt
	std::mt19937 rng(1);
	std::uniform_real_distribution<float> uni(-1.f, 1.f);
	for (int mode = 0; mode < 4; mode++) {
		Filter flt;
		std::vector<float> out;
		for (int i = 0; i < (int) SR; i++) {
			float fc = 20.f * std::pow(1000.f, 0.5f + 0.5f * std::sin(i * 0.002f));
			out.push_back(flt.process(2.f * uni(rng), fc, SR, 1.f, 1.f, mode));
		}
		CHECK(finiteAll(out, 4.f), "Belastung Modus %d\n", mode);
	}
}

static void testBogen() {
	std::printf("Bogen\n");
	// Attack 10 ms: Spitze nach ca. 10 ms
	{
		Adsr e;
		int n = 0;
		while (e.stage != Adsr::DECAY && n < SR) {
			e.process(true, false, false, false, 0.01f, 0.1f, 0.5f, 0.2f, SR);
			n++;
		}
		float ms = n * 1000.f / SR;
		CHECK(std::fabs(ms - 10.f) < 1.f, "Attack-Zeit %.2f ms\n", ms);
		// Decay auf Sustain
		for (int i = 0; i < (int) (SR * 0.3f); i++) e.process(true, false, false, false, 0.01f, 0.1f, 0.5f, 0.2f, SR);
		CHECK(std::fabs(e.env - 0.5f) < 0.01f && e.stage == Adsr::SUSTAIN, "Sustain %.3f\n", e.env);
		// Release 200 ms → < 1 % nach ca. 200 ms, dann ENDE-Impuls
		int m = 0;
		bool eocSeen = false;
		while (e.stage != Adsr::IDLE && m < SR) {
			e.process(false, false, false, false, 0.01f, 0.1f, 0.5f, 0.2f, SR);
			eocSeen |= e.eoc();
			m++;
		}
		float rms_ = m * 1000.f / SR;
		CHECK(rms_ > 150.f && rms_ < 320.f, "Release-Zeit %.1f ms\n", rms_);
		CHECK(eocSeen, "ENDE-Impuls nach Release\n");
	}
	// Schleife ohne Gate (frei laufend): A 5 ms, D 15 ms → ca. 50 Zyklen/s
	{
		Adsr e;
		int eocs = 0;
		bool last = false;
		for (int i = 0; i < (int) SR; i++) {
			e.process(false, false, true, true, 0.005f, 0.015f, 0.5f, 0.1f, SR);
			if (e.eoc() && !last) eocs++;
			last = e.eoc();
			CHECK(e.env >= 0.f && e.env <= 1.0001f, "Schleife Bereich\n");
		}
		CHECK(eocs > 35 && eocs < 70, "Schleifen-Zyklen %d\n", eocs);
	}
	// Retrigger startet Attack neu
	{
		Adsr e;
		for (int i = 0; i < 4800; i++) e.process(true, false, false, false, 0.001f, 0.01f, 0.3f, 0.1f, SR);
		e.process(true, true, false, false, 0.001f, 0.01f, 0.3f, 0.1f, SR);
		CHECK(e.stage == Adsr::ATTACK, "Retrigger\n");
	}
	CHECK(std::fabs(Adsr::timeFromKnob(0.f) - 0.001f) < 1e-6f && std::fabs(Adsr::timeFromKnob(1.f) - 10.f) < 1e-3f, "Zeitbereich\n");
}

static void testPegel() {
	std::printf("Pegel\n");
	CHECK(vcaGain(1.f, 10.f) == 1.f, "voll\n");
	CHECK(vcaGain(0.f, 10.f) == 0.f, "zu\n");
	CHECK(std::fabs(vcaGain(0.5f, 10.f) - 0.25f) < 1e-6f, "Kurve\n");
	CHECK(std::fabs(vcaGain(1.f, 5.f) - 0.5f) < 1e-6f, "CV halb\n");
	CHECK(vcaGain(1.f, -3.f) == 0.f && vcaGain(1.f, 12.f) == 1.f, "CV begrenzt\n");
}

// ---------------------------------------------------------------- Stufe 2
// Zählt steigende Flanken eines Takt-Ausgangs über `sec` Sekunden bei `bpm`
static int taktEdges(float bpm, int mul, int div, float sec, float swing = 0.f) {
	TaktCore t;
	bool last = false;
	int n = 0;
	for (int i = 0; i < (int) (SR * sec); i++) {
		bool g = t.gate(mul, div, swing);
		if (g && !last) n++;
		last = g;
		t.advance(1.f / SR, bpm);
	}
	return n;
}

static void testTakt() {
	std::printf("Takt\n");
	// 120 BPM, 10 s = 20 Schläge (Flanke bei t = 0 zählt mit)
	struct { int mul, div, soll; } f[] = {{1, 1, 20}, {2, 1, 40}, {3, 1, 60}, {16, 1, 320}, {1, 4, 5}, {1, 3, 7}, {1, 16, 2}, {1, 2, 10}};
	for (auto& x : f) {
		int n = taktEdges(120.f, x.mul, x.div, 10.f);
		CHECK(n == x.soll, "×%d÷%d: %d Flanken statt %d\n", x.mul, x.div, n, x.soll);
	}
	// alle Verhältnisse aus der Tabelle laufen und liefern Flanken
	for (int r = 0; r < RATIO_COUNT; r++) {
		int n = taktEdges(120.f, RATIO_MUL[r], RATIO_DIV[r], 8.f);
		int soll = 16 * RATIO_MUL[r] / RATIO_DIV[r] + (16 % RATIO_DIV[r] ? 1 : 0);
		CHECK(n == soll || n == soll + 1, "Verhältnis %s: %d (≈%d)\n", RATIO_LABEL[r], n, soll);
	}
	// 50 % Gate-Länge ohne Swing
	{
		TaktCore t;
		int hi = 0, all = (int) (SR * 4);
		for (int i = 0; i < all; i++) {
			hi += t.gate(1, 1, 0.f);
			t.advance(1.f / SR, 120.f);
		}
		CHECK(std::fabs(hi / (float) all - 0.5f) < 0.002f, "Gate-Länge %.4f\n", hi / (float) all);
	}
	// Swing: zweite Achtel startet bei 62,5 % (Swing 0,5) bzw. 75 % (Swing 1) des Achtelpaars
	for (float sw : {0.f, 0.5f, 1.f}) {
		TaktCore t;
		bool last = false;
		std::vector<int> e;
		for (int i = 0; i < (int) SR; i++) {
			bool g = t.gate(2, 1, sw);
			if (g && !last) e.push_back(i);
			last = g;
			t.advance(1.f / SR, 120.f);
		}
		// Paar = 1 Schlag = 0,5 s = 24000 Samples
		float soll = (0.5f + 0.25f * sw) * 24000.f;
		CHECK(e.size() >= 2 && std::abs((e[1] - e[0]) - soll) <= 2, "Swing %.1f: Abstand %d statt %.0f\n", sw, e.size() >= 2 ? e[1] - e[0] : -1, soll);
		CHECK(e.size() == 4, "Swing %.1f: %d Achtel in 1 s\n", sw, (int) e.size());
	}
	// Kein Wegdriften: 5 Minuten bei 133 BPM, ÷16 fällt immer auf einen Schlag
	{
		TaktCore t;
		bool l1 = false, l16 = false;
		int n1 = 0, n16 = 0, misses = 0;
		for (int i = 0; i < (int) (SR * 300); i++) {
			bool g1 = t.gate(1, 1, 0.f), g16 = t.gate(1, 16, 0.f);
			bool e1 = g1 && !l1, e16 = g16 && !l16;
			n1 += e1;
			n16 += e16;
			if (e16 && !e1) misses++;
			l1 = g1;
			l16 = g16;
			t.advance(1.f / SR, 133.f);
		}
		CHECK(std::abs(n1 - 665) <= 1, "5 min @133 BPM: %d Schläge\n", n1);
		CHECK(misses == 0 && std::abs(n16 - 42) <= 1, "÷16 nicht auf dem Schlag: %d (Anzahl %d)\n", misses, n16);
	}
	// Reset: sofort Schlag 1 (Gate hoch)
	{
		TaktCore t;
		for (int i = 0; i < 18000; i++) t.advance(1.f / SR, 120.f);  // 0,75 Schlag → Gate tief
		CHECK(!t.gate(1, 1, 0.f), "vor Reset tief\n");
		t.reset();
		CHECK(t.gate(1, 1, 0.f) && t.gate(1, 16, 0.f), "nach Reset hoch\n");
	}
	// Externer Takt 150 BPM (alle 0,4 s, 5 ms Impuls): ×2 liefert 2 Flanken je Impuls, ÷2 eine je zwei
	{
		TaktCore t;
		Schmitt tr;
		bool l2 = false, lh = false;
		int n2 = 0, nh = 0;
		int per = (int) (SR * 0.4f);
		for (int i = 0; i < per * 20; i++) {
			float v = (i % per) < 240 ? 10.f : 0.f;
			t.advanceExt(1.f / SR, tr.process(v));
			bool g2 = t.gate(2, 1, 0.f), gh = t.gate(1, 2, 0.f);
			if (i >= per * 2) {  // erst nach dem Einmessen zählen
				n2 += g2 && !l2;
				nh += gh && !lh;
			}
			l2 = g2;
			lh = gh;
		}
		CHECK(std::fabs(t.extBpm() - 150.f) < 0.5f, "Ext-Tempo %.2f BPM\n", t.extBpm());
		CHECK(n2 == 36, "Ext ×2: %d Flanken (18 Impulse)\n", n2);
		CHECK(nh == 9, "Ext ÷2: %d Flanken\n", nh);
	}
}

static void testWelle() {
	std::printf("Welle\n");
	for (float hz : {0.5f, 1.f, 7.f}) {
		WelleCore w;
		std::vector<float> s, all;
		for (int i = 0; i < (int) (SR * 10); i++) {
			w.process(hz, 1.f / SR);
			s.push_back(w.sin);
			all.push_back(w.tri);
			all.push_back(w.saw);
			all.push_back(w.sqr);
			all.push_back(w.morph((i % 300) / 100.f));
		}
		int zc = risingZeroCrossings(s);
		CHECK(std::abs(zc - (int) (hz * 10)) <= 1, "LFO %.1f Hz: %d Nulldurchgänge\n", hz, zc);
		CHECK(finiteAll(all, 1.0001f), "LFO-Bereich %.1f Hz\n", hz);
	}
	{
		WelleCore w;
		w.process(3.f, 1.f / SR);
		w.process(3.f, 1.f / SR);
		CHECK(w.morph(0.f) == w.sin && w.morph(1.f) == w.tri && w.morph(3.f) == w.sqr, "Morph-Endpunkte\n");
	}
	// Extrem: 0 Hz und sehr schnell bleiben stabil
	{
		WelleCore w;
		for (int i = 0; i < 1000; i++) w.process(0.f, 1.f / SR);
		CHECK(w.phase == 0.f, "0 Hz steht\n");
		for (int i = 0; i < 10000; i++) w.process(1e6f, 1.f / SR);
		CHECK(w.phase >= 0.f && w.phase < 1.f, "sehr schnell begrenzt\n");
	}
	// Takt-Folger: Impulse alle 0,5 s → 2 Hz; bei ÷4 jede 4. Flanke Ausrichtung
	{
		TaktFolger f;
		int aligns = 0, edges = 0;
		int per = (int) (SR * 0.5f);
		for (int i = 0; i < per * 12; i++) {
			bool e = (i % per) == 0;
			edges += e;
			aligns += f.process(1.f / SR, e, 4);
		}
		CHECK(std::fabs(f.freq() - 2.f) < 0.01f, "Takt-Folger %.3f Hz\n", f.freq());
		CHECK(edges == 12 && aligns == 3, "Ausrichtung ÷4: %d von %d\n", aligns, edges);
	}
}

static std::vector<int> schritte(int len, int dir, int clocks) {
	SchritteCore s;
	std::vector<int> v;
	for (int i = 0; i < clocks; i++) {
		s.clock(len, dir);
		v.push_back(s.shown(len, dir));
	}
	return v;
}

static void testSchritte() {
	std::printf("Schritte\n");
	{
		SchritteCore s;
		CHECK(s.shown(8, 0) == 0, "vor dem ersten Takt Schritt 1\n");
		std::vector<int> ende;
		std::vector<int> v;
		for (int i = 0; i < 17; i++) {
			ende.push_back(s.clock(8, SchritteCore::VOR));
			v.push_back(s.shown(8, 0));
		}
		bool ok = true;
		for (int i = 0; i < 17; i++) ok &= v[i] == i % 8;
		CHECK(ok, "vorwärts 0..7\n");
		CHECK(!ende[0] && !ende[7] && ende[8] && ende[16] && !ende[9], "ENDE beim Umlauf\n");
	}
	{
		std::vector<int> v = schritte(5, SchritteCore::RUECK, 7);
		int soll[] = {4, 3, 2, 1, 0, 4, 3};
		CHECK(std::equal(v.begin(), v.end(), soll), "rückwärts\n");
	}
	{
		std::vector<int> v = schritte(4, SchritteCore::PENDEL, 10);
		int soll[] = {0, 1, 2, 3, 2, 1, 0, 1, 2, 3};
		CHECK(std::equal(v.begin(), v.end(), soll), "pendeln\n");
		std::vector<int> e = schritte(1, SchritteCore::PENDEL, 5);
		CHECK(std::count(e.begin(), e.end(), 0) == 5, "pendeln Länge 1\n");
	}
	{
		SchritteCore s;
		int seen[8] = {};
		int ende = 0;
		bool inRange = true;
		for (int i = 0; i < 1001; i++) {
			ende += s.clock(5, SchritteCore::ZUFALL);
			int k = s.shown(5, 3);
			inRange &= k >= 0 && k < 5;
			seen[k]++;
		}
		CHECK(inRange && seen[0] && seen[1] && seen[2] && seen[3] && seen[4], "zufällig im Bereich, alle Schritte\n");
		CHECK(ende == 200, "zufällig: ENDE %d (soll 200)\n", ende);
	}
	// Länge mitten im Lauf kürzen
	{
		SchritteCore s;
		for (int i = 0; i < 7; i++) s.clock(8, 0);  // Schritt 7 (Index 6)
		CHECK(s.shown(3, 0) == 2, "kürzer: Anzeige begrenzt\n");
		s.clock(3, 0);
		CHECK(s.shown(3, 0) == 0, "kürzer: weiter bei 1\n");
	}
	// Reset: nächster Takt = Schritt 1
	{
		SchritteCore s;
		for (int i = 0; i < 5; i++) s.clock(8, 0);
		s.reset();
		CHECK(s.shown(8, 0) == 0 && s.armed, "Reset zeigt Schritt 1\n");
		s.clock(8, 0);
		CHECK(s.shown(8, 0) == 0, "erster Takt nach Reset = Schritt 1\n");
		s.clock(8, 0);
		CHECK(s.shown(8, 0) == 1, "dann Schritt 2\n");
	}
	// Grenzwerte Länge
	CHECK(schritte(0, 0, 3)[2] == 0 && schritte(99, 0, 9)[8] == 0, "Länge begrenzt 1..8\n");
}

static void testLeiter() {
	std::printf("Leiter\n");
	const float st = 1.f / 12.f;
	uint16_t chrom = skalaAuf(0, 0);
	CHECK(chrom == 0xFFF, "chromatisch\n");
	CHECK(quantize(0.04f, chrom) == 0.f, "0,48 Halbton → C\n");
	CHECK(std::fabs(quantize(0.05f, chrom) - st) < 1e-6f, "0,6 Halbton → C#\n");
	CHECK(quantize(0.5f * st, chrom) == 0.f, "Gleichstand → tiefer\n");
	uint16_t cdur = skalaAuf(1, 0);
	CHECK(quantize(st, cdur) == 0.f, "C# in C-Dur → C (Gleichstand)\n");
	CHECK(std::fabs(quantize(3 * st, cdur) - 2 * st) < 1e-6f, "D# → D\n");
	CHECK(std::fabs(quantize(6.4f * st, cdur) - 7 * st) < 1e-6f, "F#+ → G\n");
	CHECK(std::fabs(quantize(-st, cdur) + st) < 1e-6f, "H3 bleibt H3\n");
	CHECK(std::fabs(quantize(-1.5f * st, cdur) + st) < 1e-6f, "unter C4 → H3\n");
	uint16_t ddur = skalaAuf(1, 2);
	CHECK((ddur & (1 << 6)) && (ddur & (1 << 1)) && !(ddur & (1 << 5)) && !(ddur & 1), "D-Dur: Fis, Cis, kein F, kein C\n");
	CHECK(skalaAuf(5, 9) == skalaAuf(6, 6), "A-Dur-Pentatonik = Fis-Moll-Pentatonik\n");
	CHECK(quantize(0.333f, 0) == 0.333f, "leere Maske: unverändert\n");
	// Zufallseingänge: Ausgang immer erlaubt, auf Halbtonraster, nah am Eingang, stabil
	std::mt19937 rng(7);
	std::uniform_real_distribution<float> uni(-5.f, 5.f);
	bool ok = true;
	for (int sk = 0; sk < SKALA_COUNT; sk++)
		for (int r = 0; r < 12; r++) {
			uint16_t m = skalaAuf(sk, r);
			ok &= __builtin_popcount(m) == __builtin_popcount(SKALA_MASK[sk]);
			for (int i = 0; i < 300; i++) {
				float x = uni(rng);
				float q = quantize(x, m);
				int n = (int) std::lround(q * 12.f);
				int pc = ((n % 12) + 12) % 12;
				ok &= (m >> pc) & 1;
				ok &= std::fabs(q * 12.f - n) < 1e-3f;
				ok &= std::fabs(q - x) <= 3.f * st + 1e-4f;
				ok &= quantize(q, m) == q;
			}
		}
	CHECK(ok, "Zufallseingänge in allen Skalen und Grundtönen\n");
	char b[8];
	noteName(0.f, b, 8);
	CHECK(!std::strcmp(b, "C4"), "Name C4: %s\n", b);
	noteName(9 * st, b, 8);
	CHECK(!std::strcmp(b, "A4"), "Name A4: %s\n", b);
	noteName(-st, b, 8);
	CHECK(!std::strcmp(b, "H3"), "Name H3: %s\n", b);
	noteName(1.f + 1e-4f, b, 8);
	CHECK(!std::strcmp(b, "C5"), "Name C5: %s\n", b);
}

// ---------------------------------------------------------------- Stufe 3
static void testTango() {
	std::printf("Tango\n");
	for (int m = 0; m < TANGO_MUSTER; m++) {
		const TangoMuster& M = tangoMuster(m);
		TangoCore t;
		bool ok = true, endeOk = true;
		for (int i = 0; i < 3 * M.len; i++) {
			bool ende = t.clock(m, 0.f);
			int s = i % M.len;
			ok &= t.step == s;
			for (int k = 0; k < TANGO_SPUREN; k++) ok &= t.hit[k] == (bool) ((M.spur[k] >> s) & 1);
			endeOk &= ende == (i > 0 && s == 0);
		}
		CHECK(ok, "Muster %s: Treffer\n", M.name);
		CHECK(endeOk, "Muster %s: ENDE am Taktende\n", M.name);
		CHECK(M.spur[0] & 1, "Muster %s: Bass auf Schlag 1\n", M.name);
	}
	CHECK(tangoMuster(5).len == 12, "Vals 12 Schritte\n");
	// Variation nur auf freien Plätzen; volle Variation bringt Verzierungen
	{
		TangoCore t;
		int extra = 0;
		bool ok = true;
		for (int i = 0; i < 1600; i++) {
			t.clock(0, 1.f);
			const TangoMuster& M = tangoMuster(0);
			bool frei = !((M.spur[1] >> t.step) & 1) && !((M.spur[2] >> t.step) & 1);
			bool zusatz3 = t.hit[3] && !((M.spur[3] >> t.step) & 1);
			bool zusatz2 = t.hit[2] && !((M.spur[2] >> t.step) & 1);
			if (zusatz2 || zusatz3) {
				extra++;
				ok &= frei;
			}
		}
		CHECK(ok && extra > 100, "Variation: %d Verzierungen, nur auf freien Plätzen\n", extra);
	}
	// Stärke: Akzent 1, Akkord 0,6
	{
		TangoCore t;
		t.clock(1, 0.f);
		CHECK(t.staerke == 1.f, "Stärke Akzent\n");
		for (int i = 0; i < 4; i++) t.clock(1, 0.f);  // Schritt 4: nur Akkord
		CHECK(t.step == 4 && t.staerke == 0.6f, "Stärke Akkord %.2f\n", t.staerke);
	}
	// Reset: nächster Takt = Schritt 1
	{
		TangoCore t;
		for (int i = 0; i < 7; i++) t.clock(0, 0.f);
		t.reset();
		t.clock(0, 0.f);
		CHECK(t.step == 0, "Reset\n");
	}
}

static void testZufall() {
	std::printf("Zufall\n");
	// HALTEN 100 %: Schleife wiederholt sich exakt
	{
		ZufallCore z;
		std::vector<int> a, b;
		for (int i = 0; i < 8; i++) {
			z.clock(8, 1.f, 7, 2, 0.4f);
			a.push_back(z.deg[z.step]);
		}
		bool gleich = true;
		for (int r = 0; r < 20; r++)
			for (int i = 0; i < 8; i++) {
				z.clock(8, 1.f, 7, 2, 0.4f);
				gleich &= z.deg[z.step] == a[i];
			}
		CHECK(gleich, "Halten 100 %%: Schleife bleibt\n");
	}
	// HALTEN 0 %: Melodie ändert sich, bleibt im Umfang
	{
		ZufallCore z;
		std::vector<int> a;
		bool imBereich = true;
		int wechsel = 0;
		for (int i = 0; i < 8; i++) {
			z.clock(8, 0.f, 5, 2, 0.5f);
			a.push_back(z.deg[z.step]);
		}
		for (int i = 0; i < 800; i++) {
			z.clock(8, 0.f, 5, 2, 0.5f);
			int d = z.deg[z.step];
			imBereich &= d >= 0 && d <= 10;
			wechsel += d != a[i % 8];
			a[i % 8] = d;
		}
		CHECK(imBereich && wechsel > 300, "Halten 0 %%: %d Wechsel, im Umfang\n", wechsel);
	}
	// SPRUNG 0: nur Nachbarstufen; SPRUNG 1: auch weite Sprünge
	{
		ZufallCore z;
		int maxSprung0 = 0, maxSprung1 = 0;
		int p = 5;
		for (int i = 0; i < 2000; i++) {
			int n = z.neueStufe(p, 7, 2, 0.f);
			maxSprung0 = std::max(maxSprung0, std::abs(n - p));
			p = n;
		}
		p = 5;
		for (int i = 0; i < 2000; i++) {
			int n = z.neueStufe(p, 7, 2, 1.f);
			maxSprung1 = std::max(maxSprung1, std::abs(n - p));
			p = n;
		}
		CHECK(maxSprung0 == 1 && maxSprung1 >= 7, "Sprung: %d / %d\n", maxSprung0, maxSprung1);
	}
	// Töne immer in der Skala
	{
		bool ok = true;
		for (int sk = 0; sk < SKALA_COUNT; sk++)
			for (int g = 0; g < 12; g++) {
				uint16_t m = skalaAuf(sk, g);
				int l[12];
				int n = skalaListe(sk, l);
				for (int st = 0; st <= 4 * n; st++) {
					int semi = (int) std::lround(stufeVolt(st, sk, g) * 12.f);
					ok &= (m >> (((semi % 12) + 12) % 12)) & 1;
				}
				ok &= std::fabs(stufeVolt(0, sk, g) - g / 12.f) < 1e-6f;
				ok &= std::fabs(stufeVolt(n, sk, g) - (g / 12.f + 1.f)) < 1e-6f;
			}
		CHECK(ok, "Stufen in allen Skalen und Grundtönen\n");
	}
	// Dichte: Anteil der Würfe unter DICHTE ≈ DICHTE
	{
		ZufallCore z;
		int unter = 0, n = 0;
		for (int r = 0; r < 300; r++) {
			z.neu(7, 2, 0.3f);
			for (int i = 0; i < 16; i++) {
				unter += z.wurf[i] < 0.6f;
				n++;
			}
			CHECK(z.deg[0] == 0, "NEU beginnt auf dem Grundton\n");
		}
		CHECK(std::fabs(unter / (float) n - 0.6f) < 0.05f, "Dichte 60 %%: %.3f\n", unter / (float) n);
	}
}

static std::vector<int> ak(const AkkordTone& a) { return std::vector<int>(a.ton, a.ton + a.n); }

static void testAkkord() {
	std::printf("Akkord\n");
	CHECK((ak(akkordTyp(0, 0, 3, 0, false)) == std::vector<int>{0, 4, 7}), "C-Dur\n");
	CHECK((ak(akkordTyp(0, 1, 3, 0, false)) == std::vector<int>{0, 3, 7}), "c-Moll\n");
	CHECK((ak(akkordTyp(7, 2, 4, 0, false)) == std::vector<int>{7, 11, 14, 17}), "G7\n");
	CHECK((ak(akkordTyp(0, 0, 3, 1, false)) == std::vector<int>{4, 7, 12}), "C-Dur 1. Umkehrung\n");
	CHECK((ak(akkordTyp(0, 0, 3, 2, false)) == std::vector<int>{7, 12, 16}), "C-Dur 2. Umkehrung\n");
	CHECK((ak(akkordTyp(0, 3, 4, 0, true)) == std::vector<int>{-5, 0, 4, 11}), "Cmaj7 weit (Drop-2: G eine Oktave tiefer)\n");
	// A-Moll harmonisch: i, iv, V7, VI
	CHECK((ak(akkordDiatonisch(9, 9, true, 3, 0, false)) == std::vector<int>{9, 12, 16}), "a-Moll i\n");
	CHECK((ak(akkordDiatonisch(14, 9, true, 3, 0, false)) == std::vector<int>{14, 17, 21}), "d-Moll iv\n");
	CHECK((ak(akkordDiatonisch(16, 9, true, 4, 0, false)) == std::vector<int>{16, 20, 23, 26}), "E7 (V7) mit Gis\n");
	CHECK((ak(akkordDiatonisch(17, 9, true, 3, 0, false)) == std::vector<int>{17, 21, 24}), "F-Dur VI\n");
	CHECK((ak(akkordDiatonisch(10, 9, true, 3, 0, false)) == std::vector<int>{9, 12, 16}), "Ais → auf A gerundet\n");
	CHECK((ak(akkordDiatonisch(7, 0, false, 4, 0, false)) == std::vector<int>{7, 11, 14, 17}), "C-Dur: G7\n");
	CHECK((ak(akkordDiatonisch(-3, 0, false, 3, 0, false)) == std::vector<int>{-3, 0, 4}), "C-Dur: a-Moll unter C4\n");
	// alle Akkorde: aufsteigend, Umfang < 2 Oktaven
	bool ok = true;
	for (int g = -24; g <= 24; g++)
		for (int t = 0; t < AKKORD_TYPEN; t++)
			for (int n = 3; n <= 4; n++)
				for (int u = 0; u < 4; u++)
					for (int w = 0; w < 2; w++) {
						AkkordTone a = akkordTyp(g, t, n, u, w);
						AkkordTone d = akkordDiatonisch(g, (g + 36) % 12, t % 2, n, u, w);
						for (int i = 1; i < a.n; i++) ok &= a.ton[i] >= a.ton[i - 1] && d.ton[i] >= d.ton[i - 1];
						ok &= a.ton[a.n - 1] - a.ton[0] < 24 && d.ton[d.n - 1] - d.ton[0] < 24;
					}
	CHECK(ok, "alle Akkorde geordnet und kompakt\n");
}

static void testDirigent() {
	std::printf("Dirigent\n");
	// A A B A, 4 Takte, 2 Durchläufe, 16 Schritte = 512 gezählte 16tel, dann ENDE
	{
		DirigentCore d;
		CHECK(!d.clock(0, 4, 2, 16), "läuft erst nach START\n");
		d.start();
		int gezaehlt = 0, takte = 0, teile = 0, ende = 0, flanke = 0;
		std::string folge;
		std::vector<int> akk;
		while (flanke < 2000) {
			flanke++;
			bool g = d.clock(0, 4, 2, 16);
			gezaehlt += g;
			takte += d.evTakt;
			if (d.evTeil) {
				teile++;
				folge += (char) ('A' + d.teilBuchstabe(0));
			}
			if (g && d.step == 0) akk.push_back(d.akkord(0, 0, 4, 2, 16));
			if (d.evEnde) {
				ende++;
				break;
			}
		}
		CHECK(gezaehlt == 512 && flanke == 513, "Länge: %d 16tel (Flanke %d)\n", gezaehlt, flanke);
		CHECK(takte == 32 && teile == 8 && ende == 1, "Takte %d, Teile %d, Ende %d\n", takte, teile, ende);
		CHECK(folge == "AABAAABA", "Form %s\n", folge.c_str());
		// Tango Moll: A = i i iv V, B = iv iv i V; letzter Takt Tonika
		int sollA[4] = {0, 0, 5, 7}, sollB[4] = {5, 5, 0, 7};
		bool ok = (int) akk.size() == 32;
		for (int b = 0; b < 31 && ok; b++) {
			int teil = (b / 4) % 4;
			int s = teil == 2 ? sollB[b % 4] : sollA[b % 4];
			ok &= akk[b] == s;
		}
		CHECK(ok && akk[31] == 0, "Akkordfolge + Schluss auf der Tonika\n");
		CHECK(!d.running, "steht nach dem Ende\n");
	}
	// Intensität: 0..1, B lauter als A, letzter Takt klingt aus
	{
		DirigentCore d;
		d.start();
		float iA = 0, iB = 0, letzte = 1, vorletzte = 1;
		bool imBereich = true;
		for (int i = 0; i < 400; i++) {
			d.clock(0, 4, 1, 16);
			if (!d.running) break;
			float v = d.intensitaet(0, 4, 1, 16);
			imBereich &= v >= 0.f && v <= 1.f;
			if (d.teil == 1 && d.step == 0 && d.bar == 0) iA = v;
			if (d.teil == 2 && d.step == 0 && d.bar == 0) iB = v;
			if (d.letzterTakt(0, 4, 1)) {
				vorletzte = letzte;
				letzte = v;
			}
		}
		CHECK(imBereich && iB > iA, "Intensität A %.2f < B %.2f\n", iA, iB);
		CHECK(letzte < vorletzte && letzte < 0.5f, "letzter Takt klingt aus (%.2f)\n", letzte);
	}
	// endlos: nie ENDE; STOPP hält an; alle Formen/Abfolgen/Takte laufen
	{
		DirigentCore d;
		d.start();
		bool ende = false;
		for (int i = 0; i < 20000; i++) {
			d.clock(4, 2, 0, 12);
			ende |= d.evEnde;
		}
		CHECK(!ende && d.running, "endlos läuft weiter\n");
		d.stopp();
		CHECK(!d.clock(4, 2, 0, 12) && !d.running, "Stopp\n");
		bool ok = true;
		for (int f = 0; f < FORM_ZAHL; f++)
			for (int p = 0; p < PROG_ZAHL; p++)
				for (int t = 0; t < 3; t++) {
					DirigentCore e;
					e.start();
					int n = 0;
					while (e.running && n < 100000) {
						e.clock(f, TAKTE_WAHL[t], 1, 16);
						int a = e.akkord(f, p, TAKTE_WAHL[t], 1, 16);
						ok &= a >= 0 && a < 12;
						n++;
					}
					ok &= n == (int) std::strlen(FORM_TEILE[f]) * TAKTE_WAHL[t] * 16 + 1;
				}
		CHECK(ok, "alle Formen, Abfolgen und Taktzahlen\n");
	}
}

// ---------------------------------------------------------------- Stufe 4
// Grundfrequenz per Autokorrelation (Suche ±12 % um den Erwartungswert, parabolisch verfeinert)
static float grundfrequenz(const std::vector<float>& x, float erwartet) {
	int p0 = (int) (SR / erwartet);
	int lo = (int) (p0 * 0.88f), hi = (int) (p0 * 1.12f) + 1;
	int n = (int) x.size() - hi - 1;
	std::vector<double> r(hi + 2, 0.0);
	for (int lag = lo - 1; lag <= hi + 1; lag++) {
		double s = 0;
		for (int i = 0; i < n; i++) s += (double) x[i] * x[i + lag];
		r[lag] = s;
	}
	int best = lo;
	for (int lag = lo; lag <= hi; lag++)
		if (r[lag] > r[best]) best = lag;
	double a = r[best - 1], b = r[best], c = r[best + 1];
	double off = 0.5 * (a - c) / (a - 2 * b + c);
	return (float) (SR / (best + off));
}
static float cent(float f, float soll) { return 1200.f * std::log2(f / soll); }

static void testBalg() {
	std::printf("Balg\n");
	for (int reg = 0; reg < REGISTER_ZAHL; reg++) {
		for (float hz : {110.f, 220.f, 440.f}) {
			BalgStimme b;
			std::vector<float> x;
			for (int i = 0; i < (int) SR; i++) {
				float y = b.process(hz, true, 0.8f, reg, 0.f, 0.5f, 0.2f, 0.5f, SR);
				if (i > SR / 4) x.push_back(y);
			}
			const Zungenplan& Z = zungenplan(reg);
			int tief = 0;
			for (int k = 0; k < Z.n; k++) tief = std::min(tief, Z.okt[k]);
			float soll = hz * std::pow(2.f, (float) tief);
			float f = grundfrequenz(x, soll);
			CHECK(std::fabs(cent(f, soll)) < 8.f, "Balg %s %.0f Hz: %.2f Hz (%.1f Cent)\n", REGISTER_NAME[reg], soll, f, cent(f, soll));
			CHECK(finiteAll(x, 1.01f), "Balg Bereich\n");
			float rms = 0;
			for (float v : x) rms += v * v;
			rms = std::sqrt(rms / x.size());
			CHECK(rms > 0.1f && rms < 0.9f, "Balg Pegel %.2f\n", rms);
		}
	}
	// Druck regelt die Lautstärke, ohne Gate klingt sie aus
	{
		BalgStimme a, b;
		float ra = 0, rb = 0;
		for (int i = 0; i < (int) SR; i++) {
			float ya = a.process(220.f, true, 0.3f, 0, 0.f, 0.5f, 0.2f, 0.5f, SR);
			float yb = b.process(220.f, true, 1.0f, 0, 0.f, 0.5f, 0.2f, 0.5f, SR);
			if (i > SR / 2) {
				ra += ya * ya;
				rb += yb * yb;
			}
		}
		CHECK(rb > 2.f * ra, "Druck: leise %.3f < laut %.3f\n", ra, rb);
		for (int i = 0; i < (int) (SR * 0.5f); i++) a.process(220.f, false, 0.3f, 0, 0.f, 0.5f, 0.2f, 0.5f, SR);
		CHECK(a.env < 1e-3f, "Balg klingt aus (%.5f)\n", a.env);
	}
	// Musette: Tremolo macht Schwebung (Hüllkurve schwankt), ohne Tremolo nicht
	{
		auto schwankung = [](float trem) {
			BalgStimme b;
			std::vector<float> env;
			float e = 0;
			for (int i = 0; i < (int) (2 * SR); i++) {
				float y = b.process(440.f, true, 0.8f, 2, trem, 0.5f, 0.2f, 0.f, SR);
				e += 0.002f * (std::fabs(y) - e);
				if (i > SR / 2 && i % 480 == 0) env.push_back(e);
			}
			float mn = 1e9f, mx = 0.f;
			for (float v : env) {
				mn = std::min(mn, v);
				mx = std::max(mx, v);
			}
			return (mx - mn) / std::max(mx, 1e-6f);
		};
		float ohne = schwankung(0.f), mit = schwankung(20.f);
		CHECK(mit > 2.f * ohne && mit > 0.15f, "Musette-Schwebung: ohne %.3f, mit %.3f\n", ohne, mit);
	}
}

static void testSaite() {
	std::printf("Saite\n");
	for (float hz : {41.2f, 55.f, 98.f, 220.f, 440.f}) {
		for (float hell : {0.2f, 0.8f}) {
			SaiteStimme s;
			s.init(SR);
			s.zupfen(hz, hell, 0.15f, 1.f, SR);
			std::vector<float> x;
			for (int i = 0; i < (int) SR; i++) {
				float y = s.process(hz, 0.6f, hell, 0.f, 0.f, SR);
				if (i > SR / 5) x.push_back(y);
			}
			float f = grundfrequenz(x, hz);
			CHECK(std::fabs(cent(f, hz)) < 6.f, "Saite %.1f Hz (hell %.1f): %.2f Hz (%.1f Cent)\n", hz, hell, f, cent(f, hz));
			CHECK(finiteAll(x, 2.f), "Saite Bereich\n");
		}
	}
	// Dauer: kurz klingt schneller aus als lang
	{
		auto rest = [](float dauer) {
			SaiteStimme s;
			s.init(SR);
			s.zupfen(98.f, 0.5f, 0.15f, 1.f, SR);
			float e0 = 0, e1 = 0;
			for (int i = 0; i < (int) (2 * SR); i++) {
				float y = s.process(98.f, dauer, 0.5f, 0.f, 0.f, SR);
				if (i < SR / 5) e0 += y * y;
				if (i > (int) (1.8f * SR)) e1 += y * y;
			}
			return 10.f * std::log10(e1 / (e0 + 1e-12f) + 1e-12f);
		};
		float kurz = rest(0.1f), lang = rest(0.9f);
		CHECK(kurz < lang - 15.f, "Dauer: kurz %.1f dB < lang %.1f dB\n", kurz, lang);
	}
	// Bogen hält den Ton; ohne Zupfen und Bogen Stille; alles stabil mit Körper
	{
		SaiteStimme s;
		s.init(SR);
		float e = 0;
		for (int i = 0; i < (int) (3 * SR); i++) {
			float y = s.process(55.f, 0.5f, 0.5f, 1.f, 1.f, SR);
			if (i > 2 * SR) e += y * y;
		}
		float rms = std::sqrt(e / SR);
		CHECK(rms > 0.02f && rms < 2.f, "Bogen hält den Ton (%.3f)\n", rms);
		SaiteStimme t;
		t.init(SR);
		float m = 0;
		for (int i = 0; i < (int) SR; i++) m = std::max(m, std::fabs(t.process(55.f, 0.5f, 0.5f, 0.f, 1.f, SR)));
		CHECK(m == 0.f, "ohne Anregung still\n");
	}
}

static void testEcho() {
	std::printf("Echo\n");
	for (float sek : {0.05f, 0.25f, 1.0f}) {
		EchoKern e;
		e.init(SR);
		int first = -1, second = -1;
		for (int i = 0; i < (int) (2.5f * sek * SR) + 100; i++) {
			float l, r;
			e.process(i == 0 ? 1.f : 0.f, i == 0 ? 1.f : 0.f, sek, 0.5f, 1.f, false, SR, l, r);
			if (std::fabs(l) > 0.2f && first < 0) first = i;
			if (first >= 0 && i > first + 10 && std::fabs(l) > 0.1f && second < 0) second = i;
		}
		int soll = (int) std::lround(sek * SR);
		CHECK(std::abs(first - soll) <= 1, "Echo %.2f s: erstes Echo bei %d (soll %d)\n", sek, first, soll);
		CHECK(std::abs(second - 2 * soll) <= 2, "Echo %.2f s: zweites bei %d\n", sek, second);
	}
	// Rückkopplung 1,05 bleibt begrenzt; 0,6 klingt aus; Ping-Pong wechselt die Seite
	{
		EchoKern e;
		e.init(SR);
		float mx = 0, l, r;
		Rng rng;
		for (int i = 0; i < (int) (10 * SR); i++) {
			float in = i < SR ? ((rng.next() & 0xFFFF) / 32768.f - 1.f) : 0.f;
			e.process(in, in, 0.1f, 1.05f, 0.7f, false, SR, l, r);
			mx = std::max(mx, std::fabs(l));
			if (!std::isfinite(l)) {
				mx = 1e9f;
				break;
			}
		}
		CHECK(mx < 2.1f, "volle Rückkopplung begrenzt (%.2f)\n", mx);
		EchoKern p;
		p.init(SR);
		int links = -1, rechts = -1;
		for (int i = 0; i < (int) (0.5f * SR); i++) {
			p.process(i == 0 ? 1.f : 0.f, 0.f, 0.1f, 0.8f, 1.f, true, SR, l, r);
			if (links < 0 && std::fabs(l) > 0.2f) links = i;
			if (rechts < 0 && std::fabs(r) > 0.2f) rechts = i;
		}
		CHECK(std::abs(links - 4800) <= 1 && std::abs(rechts - 9600) <= 2, "Ping-Pong: links %d, rechts %d\n", links, rechts);
	}
}

static void testRaum() {
	std::printf("Raum\n");
	for (float nh : {0.2f, 0.6f}) {
		RaumKern r;
		r.init(SR);
		std::vector<float> e;
		float l, rr;
		for (int i = 0; i < (int) (6 * SR); i++) {
			r.process(i == 0 ? 1.f : 0.f, i == 0 ? 1.f : 0.f, 0.5f, nh, 0.3f, 0.f, 1.f, l, rr);
			e.push_back(l * l + rr * rr);
			if (!std::isfinite(l) || !std::isfinite(rr)) break;
		}
		CHECK(e.size() == (size_t) (6 * SR), "Raum endlich\n");
		// Energie in 100-ms-Fenstern; Abfall 60 dB ≈ eingestellte Nachhallzeit
		float t60soll = 0.3f * std::pow(66.f, nh);
		std::vector<float> win;
		for (size_t i = 0; i + 4800 <= e.size(); i += 4800) {
			double s = 0;
			for (size_t k = 0; k < 4800; k++) s += e[i + k];
			win.push_back((float) (10 * std::log10(s + 1e-30)));
		}
		// Steigung zwischen Fenster 2 und dem Fenster bei ~0,8·T60 (linear in dB)
		int a = 2, b = std::min((int) win.size() - 1, std::max(4, (int) (0.8f * t60soll / 0.1f)));
		float steigung = (win[b] - win[a]) / ((b - a) * 0.1f);  // dB/s
		float t60 = -60.f / steigung;
		CHECK(t60 > 0.6f * t60soll && t60 < 1.5f * t60soll, "Nachhall %.2f s (soll %.2f s)\n", t60, t60soll);
	}
	// Breite 0 → mono; lange Belastung mit Rauschen stabil
	{
		RaumKern r;
		r.init(SR);
		Rng rng;
		float l, rr, mx = 0, diff = 0;
		for (int i = 0; i < (int) (20 * SR); i++) {
			float in = (rng.next() & 0xFFFF) / 32768.f - 1.f;
			float in2 = (rng.next() & 0xFFFF) / 32768.f - 1.f;
			r.process(in, in2, 1.f, 1.f, 0.f, 1.f, 0.f, l, rr);
			mx = std::max(mx, std::fabs(l));
			diff = std::max(diff, std::fabs(l - rr));
		}
		CHECK(std::isfinite(mx) && mx > 0.1f && mx < 20.f, "Raum stabil bei 20 s Rauschen, größter Nachhall (%.2f)\n", mx);
		CHECK(diff < 1e-5f, "Breite 0 = mono\n");
	}
}

// ---------------------------------------------------------------- Stufe 5
static void testMitschnitt() {
	std::printf("Mitschnitt\n");
	// WAV schreiben und zurücklesen
	{
		const char* pfad = "/tmp/clee_test.wav";
		WavSchreiber w;
		CHECK(w.oeffnen(pfad, 48000.f, 2), "WAV öffnen\n");
		std::vector<float> blk(2 * 480);
		for (int b = 0; b < 100; b++) {
			for (int i = 0; i < 480; i++) {
				float t = (b * 480 + i) / 48000.f;
				blk[2 * i] = 0.5f * std::sin(2 * PI_F * 440.f * t);
				blk[2 * i + 1] = -0.25f;
			}
			w.schreiben(blk.data(), 480);
		}
		w.schliessen();
		FILE* f = std::fopen(pfad, "rb");
		unsigned char h[44];
		size_t n = f ? std::fread(h, 1, 44, f) : 0;
		auto rd32 = [&](int o) { return (uint32_t) h[o] | (h[o + 1] << 8) | (h[o + 2] << 16) | ((uint32_t) h[o + 3] << 24); };
		auto rd16 = [&](int o) { return (uint16_t) (h[o] | (h[o + 1] << 8)); };
		CHECK(n == 44 && !std::memcmp(h, "RIFF", 4) && !std::memcmp(h + 8, "WAVEfmt ", 8) && !std::memcmp(h + 36, "data", 4), "WAV-Kopf\n");
		CHECK(rd16(22) == 2 && rd32(24) == 48000 && rd16(34) == 24 && rd16(32) == 6, "WAV-Format 2 Kanäle, 48 kHz, 24 Bit\n");
		CHECK(rd32(40) == 48000u * 6 && rd32(4) == 36 + 48000u * 6, "WAV-Längen\n");
		// Sample 1 rechts = -0,25
		unsigned char s[6];
		std::fseek(f, 44 + 6, SEEK_SET);
		CHECK(std::fread(s, 1, 6, f) == 6, "WAV lesen\n");
		int32_t r = (int32_t) ((s[3] | (s[4] << 8) | (s[5] << 16)) << 8) >> 8;
		CHECK(std::abs(r - (-2097152)) <= 1, "WAV-Wert %d\n", r);
		std::fseek(f, 0, SEEK_END);
		CHECK(std::ftell(f) == 44 + 48000 * 6, "WAV-Dateigröße\n");
		std::fclose(f);
	}
	// Gate-Betrieb: START 2 s hoch → Ausklang 3 s → fertig nach 5 s
	{
		MitschnittAblauf a;
		float dt = 1.f / 1000.f;
		int start = -1, fertig = -1;
		bool vorher = false;
		for (int i = 0; i < 8000; i++) {
			bool p = i >= 100 && i < 2100;
			a.schritt(dt, p && !vorher, p, false, 3.f);
			vorher = p;
			if (a.evStart) start = i;
			if (a.evFertig) fertig = i;
		}
		CHECK(start == 100 && std::abs(fertig - 5100) <= 2, "Gate-Betrieb: Start %d, fertig %d\n", start, fertig);
	}
	// Trigger-Betrieb: kurzer Impuls startet, STOPP beendet; zweiter START während Aufnahme ändert nichts
	{
		MitschnittAblauf a;
		float dt = 1.f / 1000.f;
		int starts = 0, fertig = -1;
		for (int i = 0; i < 6000; i++) {
			bool p = (i >= 10 && i < 12) || (i >= 500 && i < 502);
			bool fl = (i == 10) || (i == 500);
			a.schritt(dt, fl, p, i == 3000, 1.f);
			starts += a.evStart;
			if (a.evFertig) fertig = i;
		}
		CHECK(starts == 1 && std::abs(fertig - 4000) <= 2, "Trigger-Betrieb: %d Starts, fertig %d\n", starts, fertig);
		CHECK(!a.nimmtAuf(), "danach bereit\n");
	}
}

static void testBruecke() {
	std::printf("Brücke\n");
	for (float sr : {44100.f, 48000.f, 96000.f}) {
		for (float hz : {41.2f, 55.f, 110.f, 220.f, 440.f, 880.f, 1760.f}) {
			for (int form = 0; form < 3; form++) {
				Tonhoehe t;
				t.init(sr);
				ToneOsc o;
				BalgStimme b;
				for (int i = 0; i < (int) (0.6f * sr); i++) {
					float x;
					if (form == 2) x = b.process(hz, true, 0.8f, 0, 0.f, 0.5f, 0.2f, 0.5f, sr);
					else {
						o.process(hz, sr, 0.5f, false);
						x = form == 0 ? o.sin : o.saw;
					}
					t.push(0.5f * x, sr);
				}
				const char* fn[3] = {"Sinus", "Säge", "Balg"};
				CHECK(t.sicherheit > 0.8f && std::fabs(cent(t.freq, hz)) < 5.f, "Tonhöhe %s %.1f Hz @%.0f: %.2f Hz (%.1f Cent, Sicherheit %.2f)\n", fn[form],
				      hz, sr, t.freq, cent(t.freq, hz), t.sicherheit);
			}
		}
	}
	// Stille → nichts; Rauschen → keine sichere Erkennung
	{
		Tonhoehe t;
		t.init(SR);
		for (int i = 0; i < (int) SR; i++) t.push(0.f, SR);
		CHECK(t.sicherheit == 0.f, "Stille\n");
		Rng rng;
		int sicher = 0, n = 0;
		for (int i = 0; i < (int) (2 * SR); i++)
			if (t.push(((rng.next() & 0xFFFF) / 32768.f - 1.f) * 0.5f, SR)) {
				n++;
				sicher += t.sicherheit > 0.9f;
			}
		CHECK(n > 50 && sicher < n / 10, "Rauschen: %d von %d sicher\n", sicher, n);
	}
	// Hz ↔ Volt
	CHECK(std::fabs(hzZuVolt(261.6256f, 440.f)) < 1e-4f && std::fabs(hzZuVolt(440.f, 440.f) - 0.75f) < 1e-5f, "Hz → Volt\n");
	CHECK(std::fabs(hzZuVolt(432.f, 432.f) - 0.75f) < 1e-5f, "Stimmton 432 Hz\n");
	// Auto-Stimmen: Hardware 70 mV zu hoch → Korrektur −70 mV in wenigen Sekunden
	{
		AutoStimmen a;
		float hw = 0.07f, soll = 0.3f;
		for (int i = 0; i < 400; i++) {  // 4 s in 10-ms-Schritten
			float ist = soll + a.korr + hw;
			a.schritt(soll, ist, 0.01f);
		}
		CHECK(std::fabs(a.korr + hw) < 0.002f, "Auto-Stimmen: Korrektur %.4f V\n", a.korr);
		AutoStimmen b;
		b.schritt(0.f, 1.f, 0.01f);
		CHECK(b.korr == 0.f, "Oktavfehler ignoriert\n");
	}
}

int main() {
	testTon();
	testSieb();
	testBogen();
	testPegel();
	testTakt();
	testWelle();
	testSchritte();
	testLeiter();
	testTango();
	testZufall();
	testAkkord();
	testDirigent();
	testBalg();
	testSaite();
	testEcho();
	testRaum();
	testMitschnitt();
	testBruecke();
	std::printf("%d Prüfungen, %d Fehler\n", checks, failures);
	return failures ? 1 : 0;
}
