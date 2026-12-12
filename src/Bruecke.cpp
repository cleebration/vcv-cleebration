// Brücke – Hardware ↔ Rack: hört das Audio eines Hardware-Synths (über das Audio-Modul) und gibt TON (Tonhöhe
// als 1 V/Okt), GATE und HÜLLE aus; Stimmgerät mit Anzeige und Leuchten (TIEF / OK / HOCH); STIMMTON 415–466 Hz.
// AUTO-STIMMEN: V/OKT hinein (was die Hardware spielen soll) → V/OKT hinaus = V/OKT + KORREKTUR, die so nachgeregelt
// wird, dass die Hardware genau trifft (für CV-Hardware über ein DC-gekoppeltes Interface).
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_bruecke.hpp"
#include "layout/Bruecke.hpp"

namespace L = layout::bruecke;

struct Bruecke : Module {
	enum ParamId { THRESH_PARAM, A4_PARAM, AUTO_PARAM, PARAMS_LEN };
	enum InputId { AUDIO_INPUT, VOCT_INPUT, INPUTS_LEN };
	enum OutputId { PITCH_OUTPUT, GATE_OUTPUT, ENV_OUTPUT, VOCT_OUTPUT, CORR_OUTPUT, OUTPUTS_LEN };
	enum LightId { FLAT_LIGHT, OK_LIGHT, SHARP_LIGHT, LIGHTS_LEN };

	clee::Tonhoehe ton;
	clee::AutoStimmen autoSt;
	float sr = 0.f;
	float env = 0.f;
	float pitchV = 0.f;
	bool hatTon = false;
	float cent = 0.f;
	float hz = 0.f;
	float seitAnalyse = 0.f;

	Bruecke() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(THRESH_PARAM, -60.f, 0.f, -36.f, "Schwelle für GATE und Erkennung", " dB");
		configParam(A4_PARAM, 415.f, 466.f, 440.f, "Stimmton A4", " Hz");
		configSwitch(AUTO_PARAM, 0.f, 1.f, 0.f, "Auto-Stimmen", {"aus (Korrektur bleibt)", "an (regelt nach)"});
		configInput(AUDIO_INPUT, "Audio vom Hardware-Synth");
		configInput(VOCT_INPUT, "Soll-Tonhöhe (1 V/Okt) – was die Hardware spielen soll");
		configOutput(PITCH_OUTPUT, "Erkannte Tonhöhe (1 V/Okt, hält den letzten Ton)");
		configOutput(GATE_OUTPUT, "Gate (Ton über der Schwelle)");
		configOutput(ENV_OUTPUT, "Hüllkurve (0–10 V)");
		configOutput(VOCT_OUTPUT, "V/OKT + Korrektur (zur Hardware)");
		configOutput(CORR_OUTPUT, "Korrektur (V)");
		configLight(FLAT_LIGHT, "zu tief");
		configLight(OK_LIGHT, "stimmt (±5 Cent)");
		configLight(SHARP_LIGHT, "zu hoch");
	}

	json_t* dataToJson() override {
		json_t* root = json_object();
		json_object_set_new(root, "korrektur", json_real(autoSt.korr));
		return root;
	}
	void dataFromJson(json_t* root) override {
		json_t* k = json_object_get(root, "korrektur");
		if (k) autoSt.korr = (float) json_number_value(k);
	}
	void onReset() override { autoSt.korr = 0.f; }

	void process(const ProcessArgs& args) override {
		if (sr != args.sampleRate) {
			ton.init(args.sampleRate);
			sr = args.sampleRate;
		}
		float a4 = params[A4_PARAM].getValue();
		float x = inputs[AUDIO_INPUT].getVoltage();
		// Hüllkurve (schnell an, langsam ab)
		float ax = std::fabs(x);
		float k = ax > env ? 1.f - std::exp(-1.f / (0.002f * sr)) : 1.f - std::exp(-1.f / (0.08f * sr));
		env += k * (ax - env);
		float schwelle = 5.f * std::pow(10.f, params[THRESH_PARAM].getValue() / 20.f);
		bool gate = env > schwelle;
		seitAnalyse += args.sampleTime;
		bool voct = inputs[VOCT_INPUT].isConnected();
		float soll = inputs[VOCT_INPUT].getVoltage();
		if (ton.push(x / 5.f, sr)) {
			if (gate && ton.sicherheit > 0.85f && ton.freq > 20.f) {
				hz = ton.freq;
				pitchV = clee::hzZuVolt(hz, a4);
				hatTon = true;
				if (voct) cent = (pitchV - soll) * 1200.f;
				else cent = (pitchV * 12.f - std::round(pitchV * 12.f)) * 100.f;
				if (voct && params[AUTO_PARAM].getValue() > 0.5f) autoSt.schritt(soll, pitchV, seitAnalyse);
			}
			else if (!gate)
				hatTon = false;
			seitAnalyse = 0.f;
		}
		outputs[PITCH_OUTPUT].setVoltage(pitchV);
		outputs[GATE_OUTPUT].setVoltage(gate ? 10.f : 0.f);
		outputs[ENV_OUTPUT].setVoltage(clamp(env * 2.f, 0.f, 10.f));
		outputs[VOCT_OUTPUT].setVoltage(soll + autoSt.korr);
		outputs[CORR_OUTPUT].setVoltage(autoSt.korr);
		bool an = hatTon && gate;
		lights[FLAT_LIGHT].setBrightness(an && cent < -5.f ? 1.f : 0.f);
		lights[OK_LIGHT].setBrightness(an && std::fabs(cent) <= 5.f ? 1.f : 0.f);
		lights[SHARP_LIGHT].setBrightness(an && cent > 5.f ? 1.f : 0.f);
	}

	std::string zeile(int i) {
		if (i == 0) {
			if (!hatTon) return "--";
			char n[8];
			clee::noteName(pitchV, n, sizeof(n));
			return string::f("%-4s %+5.1f ct", n, cent);
		}
		if (params[AUTO_PARAM].getValue() > 0.5f || autoSt.korr != 0.f)
			return string::f("%.1f Hz  Korr %+.0f mV", hatTon ? hz : 0.f, autoSt.korr * 1000.f);
		return hatTon ? string::f("%.2f Hz", hz) : "kein Ton";
	}
};

struct BrueckeWidget : ModuleWidget {
	BrueckeWidget(Bruecke* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Bruecke.svg")));
		using namespace clee;
		Anzeige* a = new Anzeige;
		a->box.size = mm2px(Vec(L::TUNER_DISPLAY_SIZE.x, L::TUNER_DISPLAY_SIZE.y));
		a->box.pos = mm(L::TUNER_DISPLAY.x, L::TUNER_DISPLAY.y).minus(a->box.size.div(2.f));
		a->zeile = [=](int i) -> std::string { return module ? module->zeile(i) : (i == 0 ? "A2    +0.0 ct" : "110.00 Hz"); };
		addChild(a);
		addParam(createParamCentered<KnobGrossB>(mm(L::THRESH_PARAM.x, L::THRESH_PARAM.y), module, Bruecke::THRESH_PARAM));
		addParam(createParamCentered<KnobGrossB>(mm(L::A4_PARAM.x, L::A4_PARAM.y), module, Bruecke::A4_PARAM));
		addParam(createParamCentered<TasterB>(mm(L::AUTO_PARAM.x, L::AUTO_PARAM.y), module, Bruecke::AUTO_PARAM));
		addChild(createLightCentered<LeuchteB>(mm(L::FLAT_LIGHT.x, L::FLAT_LIGHT.y), module, Bruecke::FLAT_LIGHT));
		addChild(createLightCentered<LeuchteB>(mm(L::OK_LIGHT.x, L::OK_LIGHT.y), module, Bruecke::OK_LIGHT));
		addChild(createLightCentered<LeuchteB>(mm(L::SHARP_LIGHT.x, L::SHARP_LIGHT.y), module, Bruecke::SHARP_LIGHT));
		addInput(createInputCentered<Buchse>(mm(L::AUDIO_IN.x, L::AUDIO_IN.y), module, Bruecke::AUDIO_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::VOCT_IN.x, L::VOCT_IN.y), module, Bruecke::VOCT_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::PITCH_OUT.x, L::PITCH_OUT.y), module, Bruecke::PITCH_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::GATE_OUT.x, L::GATE_OUT.y), module, Bruecke::GATE_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::ENV_OUT.x, L::ENV_OUT.y), module, Bruecke::ENV_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::VOCT_OUT.x, L::VOCT_OUT.y), module, Bruecke::VOCT_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::CORR_OUT.x, L::CORR_OUT.y), module, Bruecke::CORR_OUTPUT));
	}

	void appendContextMenu(Menu* menu) override {
		Bruecke* m = dynamic_cast<Bruecke*>(module);
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Korrektur auf 0 setzen", "", [=]() { m->autoSt.korr = 0.f; }));
	}
};

Model* modelBruecke = createModel<Bruecke, BrueckeWidget>("Bruecke");
