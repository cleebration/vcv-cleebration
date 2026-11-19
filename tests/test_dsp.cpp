// Offline-Tests für den Klangkern. Bauen + starten: make -C tests
#include "../src/dsp/clee_dsp.hpp"
#include "../src/dsp/clee_zeit.hpp"
#include <cstring>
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

int main() {
	testTon();
	testSieb();
	testBogen();
	testPegel();
	testTakt();
	testWelle();
	testSchritte();
	testLeiter();
	std::printf("%d Prüfungen, %d Fehler\n", checks, failures);
	return failures ? 1 : 0;
}
