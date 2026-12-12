// Mitschnitt – nimmt Stereo als WAV (24 Bit) auf: START (Trigger oder Gate, z. B. LÄUFT vom Dirigenten) beginnt,
// STOPP / Ende des Gates / Taster beendet – danach läuft AUSKLANG (0–20 s) für Hall und Echo weiter, dann wird
// die Datei geschlossen. Dateiname „JJJJ-MM-TT hhmmss Mitschnitt.wav“; Ordner im Rechtsklick-Menü wählbar.
// Geschrieben wird in einem eigenen Thread (Ringpuffer) – der Audio-Thread wartet nie auf die Festplatte.
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_bruecke.hpp"
#include "layout/Mitschnitt.hpp"
#include <osdialog.h>
#include <atomic>
#include <mutex>
#include <ctime>
#include <thread>

namespace L = layout::mitschnitt;

struct Mitschnitt : Module {
	enum ParamId { TAIL_PARAM, GAIN_PARAM, REC_PARAM, PARAMS_LEN };
	enum InputId { L_INPUT, R_INPUT, START_INPUT, STOP_INPUT, INPUTS_LEN };
	enum OutputId { REC_OUTPUT, DONE_OUTPUT, OUTPUTS_LEN };
	enum LightId { REC_LIGHT, CLIP_LIGHT, LIGHTS_LEN };

	clee::MitschnittAblauf ablauf;
	clee::Schmitt startTrig, stopTrig, recButton;
	dsp::PulseGenerator donePulse;
	dsp::RingBuffer<float, (1 << 19)> rb;  // ≈ 5 s Stereo bei 48 kHz
	clee::WavSchreiber wav;
	std::thread schreiber;
	std::atomic<bool> schreibAktiv{false};
	std::atomic<bool> threadFertig{true};
	std::atomic<int> verloren{0};
	std::string ordner;   // nur unter ordnerSperre ändern/lesen (UI- und Schreib-Thread)
	std::mutex ordnerSperre;
	char datei[96] = "";  // zuletzt begonnene Datei (nur Name) – feste Felder: Anzeige liest ohne Sperre
	std::atomic<bool> fehler{false};
	float sekunden = 0.f;
	float clipHalten = 0.f;

	Mitschnitt() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(TAIL_PARAM, 0.f, 20.f, 4.f, "Ausklang nach dem Ende", " s");
		configParam(GAIN_PARAM, 0.f, 2.f, 1.f, "Pegel", " dB", -10.f, 20.f);
		configButton(REC_PARAM, "Aufnahme starten / beenden");
		configInput(L_INPUT, "Eingang links (±10 V = Vollaussteuerung)");
		configInput(R_INPUT, "Eingang rechts (offen = links)");
		configInput(START_INPUT, "Start (Trigger; als Gate: Aufnahme solange hoch)");
		configInput(STOP_INPUT, "Stopp (Trigger)");
		configOutput(REC_OUTPUT, "Aufnahme läuft (Gate, inkl. Ausklang)");
		configOutput(DONE_OUTPUT, "Datei fertig (Trigger)");
		configLight(REC_LIGHT, "Aufnahme");
		configLight(CLIP_LIGHT, "Übersteuert");
		ordner = asset::user("Mitschnitte");
	}

	~Mitschnitt() {
		schreibAktiv = false;
		if (schreiber.joinable()) schreiber.join();
	}

	std::string holeOrdner() {
		std::lock_guard<std::mutex> l(ordnerSperre);
		return ordner;
	}
	void setzeOrdner(const std::string& o) {
		std::lock_guard<std::mutex> l(ordnerSperre);
		ordner = o;
	}

	json_t* dataToJson() override {
		json_t* root = json_object();
		json_object_set_new(root, "ordner", json_string(holeOrdner().c_str()));
		return root;
	}
	void dataFromJson(json_t* root) override {
		json_t* o = json_object_get(root, "ordner");
		if (o && json_string_value(o)) setzeOrdner(json_string_value(o));
	}

	// Schreib-Thread: legt Ordner und Datei an (keine Festplatte im Audio-Thread), schreibt, schließt
	void schreibSchleife(std::string ord, std::string name, float sr) {
		system::createDirectories(ord);
		bool ok = wav.oeffnen(system::join(ord, name), sr, 2);
		if (!ok) fehler = true;
		float tmp[8192];
		while (schreibAktiv || !rb.empty()) {
			size_t n = std::min(rb.size(), (size_t) 8192) & ~(size_t) 1;
			for (size_t i = 0; i < n; i++) tmp[i] = rb.shift();
			if (n && ok) wav.schreiben(tmp, (int) (n / 2));
			if (!n) std::this_thread::sleep_for(std::chrono::milliseconds(3));
		}
		wav.schliessen();
		threadFertig = true;
	}

	void dateiStarten(float sr) {
		if (schreiber.joinable()) schreiber.join();  // vorige Datei ist dann schon zu (Ausklang ist vorbei)
		char name[64];
		std::time_t t = std::time(nullptr);
		std::strftime(name, sizeof(name), "%Y-%m-%d %H%M%S Mitschnitt.wav", std::localtime(&t));
		std::snprintf(datei, sizeof(datei), "%s", name);
		fehler = false;
		verloren = 0;
		sekunden = 0.f;
		threadFertig = false;
		schreibAktiv = true;
		schreiber = std::thread(&Mitschnitt::schreibSchleife, this, holeOrdner(), std::string(name), sr);
	}

	void dateiBeenden() { schreibAktiv = false; }

	void process(const ProcessArgs& args) override {
		bool startPegel = inputs[START_INPUT].getVoltage() >= 1.f;
		bool startFlanke = startTrig.process(inputs[START_INPUT].getVoltage());
		bool knopf = recButton.process(params[REC_PARAM].getValue() * 10.f);
		bool stopp = stopTrig.process(inputs[STOP_INPUT].getVoltage());
		if (knopf) {
			if (ablauf.z == clee::MitschnittAblauf::AUFNAHME) stopp = true;
			else startFlanke = true;
		}
		ablauf.schritt(args.sampleTime, startFlanke, startPegel, stopp, params[TAIL_PARAM].getValue());
		if (ablauf.evStart) dateiStarten(args.sampleRate);
		if (ablauf.evFertig) {
			dateiBeenden();
			donePulse.trigger(1e-3f);
		}

		float g = params[GAIN_PARAM].getValue();
		float l = inputs[L_INPUT].getVoltage() / 10.f * g;
		float r = (inputs[R_INPUT].isConnected() ? inputs[R_INPUT].getVoltage() : inputs[L_INPUT].getVoltage()) / 10.f * g;
		if (std::fabs(l) > 1.f || std::fabs(r) > 1.f) clipHalten = 0.3f;
		clipHalten -= args.sampleTime;

		if (ablauf.nimmtAuf() && schreibAktiv) {
			if (rb.capacity() - rb.size() >= 2) {
				rb.push(l);
				rb.push(r);
			}
			else
				verloren++;
			sekunden += args.sampleTime;
		}
		outputs[REC_OUTPUT].setVoltage(ablauf.nimmtAuf() ? 10.f : 0.f);
		outputs[DONE_OUTPUT].setVoltage(donePulse.process(args.sampleTime) ? 10.f : 0.f);
		float blink = ablauf.z == clee::MitschnittAblauf::AUSKLANG ? (std::fmod(sekunden, 0.5f) < 0.25f ? 1.f : 0.2f) : 1.f;
		lights[REC_LIGHT].setBrightness(ablauf.nimmtAuf() ? blink : 0.f);
		lights[CLIP_LIGHT].setBrightness(clipHalten > 0.f ? 1.f : 0.f);
	}

	std::string zeile(int i) {
		if (i == 0) {
			int s = (int) sekunden;
			if (fehler) return "FEHLER";
			if (ablauf.z == clee::MitschnittAblauf::AUFNAHME) return string::f("AUFNAHME %02d:%02d", s / 60, s % 60);
			if (ablauf.z == clee::MitschnittAblauf::AUSKLANG) return string::f("AUSKLANG %.1f s", std::max(0.f, ablauf.ausklangRest));
			return "BEREIT";
		}
		if (fehler) return "Ordner nicht beschreibbar";
		if (verloren > 0) return string::f("%d Samples verloren", (int) verloren);
		if (datei[0]) return datei;
		return "Ordner: Rechtsklick";
	}
};

struct MitschnittWidget : ModuleWidget {
	MitschnittWidget(Mitschnitt* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Mitschnitt.svg")));
		using namespace clee;
		Anzeige* a = new Anzeige;
		a->box.size = mm2px(Vec(L::STATUS_DISPLAY_SIZE.x, L::STATUS_DISPLAY_SIZE.y));
		a->box.pos = mm(L::STATUS_DISPLAY.x, L::STATUS_DISPLAY.y).minus(a->box.size.div(2.f));
		a->zeile = [=](int i) -> std::string { return module ? module->zeile(i) : (i == 0 ? "BEREIT" : "2026-12-12 120000 Mitschnitt.wav"); };
		addChild(a);
		addParam(createParamCentered<KnobGrossB>(mm(L::TAIL_PARAM.x, L::TAIL_PARAM.y), module, Mitschnitt::TAIL_PARAM));
		addParam(createParamCentered<KnobGrossB>(mm(L::GAIN_PARAM.x, L::GAIN_PARAM.y), module, Mitschnitt::GAIN_PARAM));
		addParam(createParamCentered<TasterKurzB>(mm(L::REC_PARAM.x, L::REC_PARAM.y), module, Mitschnitt::REC_PARAM));
		addChild(createLightCentered<LeuchteB>(mm(L::REC_LIGHT.x, L::REC_LIGHT.y), module, Mitschnitt::REC_LIGHT));
		addChild(createLightCentered<LeuchteB>(mm(L::CLIP_LIGHT.x, L::CLIP_LIGHT.y), module, Mitschnitt::CLIP_LIGHT));
		addInput(createInputCentered<Buchse>(mm(L::L_IN.x, L::L_IN.y), module, Mitschnitt::L_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::R_IN.x, L::R_IN.y), module, Mitschnitt::R_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::START_IN.x, L::START_IN.y), module, Mitschnitt::START_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::STOP_IN.x, L::STOP_IN.y), module, Mitschnitt::STOP_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::REC_OUT.x, L::REC_OUT.y), module, Mitschnitt::REC_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::DONE_OUT.x, L::DONE_OUT.y), module, Mitschnitt::DONE_OUTPUT));
	}

	void appendContextMenu(Menu* menu) override {
		Mitschnitt* m = dynamic_cast<Mitschnitt*>(module);
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Ordner: " + m->holeOrdner()));
		menu->addChild(createMenuItem("Ordner wählen …", "", [=]() {
			char* pfad = osdialog_file(OSDIALOG_OPEN_DIR, m->holeOrdner().c_str(), NULL, NULL);
			if (pfad) {
				m->setzeOrdner(pfad);
				std::free(pfad);
			}
		}));
		menu->addChild(createMenuItem("Ordner öffnen", "", [=]() {
			std::string o = m->holeOrdner();
			system::createDirectories(o);
			system::openDirectory(o);
		}));
		if (m->datei[0]) menu->addChild(createMenuLabel(std::string("Zuletzt: ") + m->datei));
	}
};

Model* modelMitschnitt = createModel<Mitschnitt, MitschnittWidget>("Mitschnitt");
