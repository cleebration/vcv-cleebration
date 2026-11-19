// Offline-Tests für den Klangkern. Bauen + starten: make -C tests
#include "../src/dsp/clee_dsp.hpp"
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

int main() {
	testTon();
	testSieb();
	testBogen();
	testPegel();
	std::printf("%d Prüfungen, %d Fehler\n", checks, failures);
	return failures ? 1 : 0;
}
