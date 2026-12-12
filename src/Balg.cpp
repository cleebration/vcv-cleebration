// Balg – Akkordeon-/Bandoneon-Stimme: Zungen-Klang mit 5 Registern (Bandoneon, Musette, Akkordeon, Bass),
// DRUCK wie der Balg (BALG-Eingang = Balgdruck 0–10 V, sonst Gate), FARBE, TREMOLO (Musette-Schwebung),
// ANSPRACHE und KÖRPER (Gehäuse-Resonanz). Polyfon bis 16 Stimmen; AUS = Summe, ALLE = polyfon.
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_klang.hpp"
#include "layout/Balg.hpp"

namespace L = layout::balg;

struct Balg : Module {
	enum ParamId { REG_PARAM, PRESS_PARAM, COLOR_PARAM, OCT_PARAM, TREM_PARAM, ATTACK_PARAM, BODY_PARAM, PARAMS_LEN };
	enum InputId { VOCT_INPUT, GATE_INPUT, PRESS_INPUT, COLOR_INPUT, TREM_INPUT, INPUTS_LEN };
	enum OutputId { OUT_OUTPUT, POLY_OUTPUT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	clee::BalgStimme stimme[PORT_MAX_CHANNELS];

	Balg() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		std::vector<std::string> reg(clee::REGISTER_NAME, clee::REGISTER_NAME + clee::REGISTER_ZAHL);
		configSwitch(REG_PARAM, 0.f, clee::REGISTER_ZAHL - 1, 0.f, "Register", reg);
		configParam(PRESS_PARAM, 0.f, 1.f, 0.8f, "Druck", " %", 0.f, 100.f);
		configParam(COLOR_PARAM, 0.f, 1.f, 0.5f, "Farbe (dunkel → hell)", " %", 0.f, 100.f);
		configSwitch(OCT_PARAM, -2.f, 2.f, 0.f, "Oktave", {"-2", "-1", "0", "+1", "+2"});
		configParam(TREM_PARAM, 0.f, 30.f, 12.f, "Tremolo (Verstimmung der Musette-Zungen)", " Cent");
		configParam(ATTACK_PARAM, 0.f, 1.f, 0.25f, "Ansprache (schnell → weich)", " %", 0.f, 100.f);
		configParam(BODY_PARAM, 0.f, 1.f, 0.5f, "Körper (Gehäuse-Resonanz)", " %", 0.f, 100.f);
		configInput(VOCT_INPUT, "Tonhöhe (1 V/Oktave)");
		configInput(GATE_INPUT, "Gate");
		configInput(PRESS_INPUT, "Balgdruck (0–10 V)");
		configInput(COLOR_INPUT, "Farbe-CV (10 V = voll)");
		configInput(TREM_INPUT, "Tremolo-CV (10 V = 30 Cent)");
		configOutput(OUT_OUTPUT, "Summe (mono)");
		configOutput(POLY_OUTPUT, "Alle Stimmen (polyfon)");
	}

	void onReset() override {
		for (int c = 0; c < PORT_MAX_CHANNELS; c++) stimme[c] = clee::BalgStimme();
	}

	void process(const ProcessArgs& args) override {
		int ch = std::max(1, std::max(inputs[VOCT_INPUT].getChannels(), inputs[GATE_INPUT].getChannels()));
		int reg = (int) std::round(params[REG_PARAM].getValue());
		float okt = std::round(params[OCT_PARAM].getValue());
		float trem = clamp(params[TREM_PARAM].getValue() + 3.f * inputs[TREM_INPUT].getVoltage(), 0.f, 60.f);
		float farbe = clamp(params[COLOR_PARAM].getValue() + inputs[COLOR_INPUT].getVoltage() / 10.f, 0.f, 1.f);
		float anspr = params[ATTACK_PARAM].getValue();
		float koerper = params[BODY_PARAM].getValue();
		bool balg = inputs[PRESS_INPUT].isConnected();
		bool gateDa = inputs[GATE_INPUT].isConnected();
		float summe = 0.f;
		for (int c = 0; c < ch; c++) {
			float voct = inputs[VOCT_INPUT].getPolyVoltage(c) + okt;
			float f = clee::FREQ_C4_HZ * std::pow(2.f, clamp(voct, -6.f, 6.f));
			// ohne Gate-Kabel spielt der Balg allein (Druck = Lautstärke)
			bool gate = gateDa ? inputs[GATE_INPUT].getPolyVoltage(c) >= 1.f : balg;
			float druck = params[PRESS_PARAM].getValue();
			if (balg) druck *= clamp(inputs[PRESS_INPUT].getPolyVoltage(c) / 10.f, 0.f, 1.f);
			float y = stimme[c].process(f, gate, druck, reg, trem, farbe, anspr, koerper, args.sampleRate);
			outputs[POLY_OUTPUT].setVoltage(5.f * y, c);
			summe += y;
		}
		outputs[POLY_OUTPUT].setChannels(ch);
		outputs[OUT_OUTPUT].setVoltage(5.f * summe / std::sqrt((float) ch));
	}
};

struct BalgWidget : ModuleWidget {
	BalgWidget(Balg* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Balg.svg")));
		using namespace clee;
		addParam(createParamCentered<KnobGrossK>(mm(L::REG_PARAM.x, L::REG_PARAM.y), module, Balg::REG_PARAM));
		addParam(createParamCentered<KnobGrossK>(mm(L::PRESS_PARAM.x, L::PRESS_PARAM.y), module, Balg::PRESS_PARAM));
		addParam(createParamCentered<KnobGrossK>(mm(L::COLOR_PARAM.x, L::COLOR_PARAM.y), module, Balg::COLOR_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::OCT_PARAM.x, L::OCT_PARAM.y), module, Balg::OCT_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::TREM_PARAM.x, L::TREM_PARAM.y), module, Balg::TREM_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::ATTACK_PARAM.x, L::ATTACK_PARAM.y), module, Balg::ATTACK_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::BODY_PARAM.x, L::BODY_PARAM.y), module, Balg::BODY_PARAM));
		addInput(createInputCentered<Buchse>(mm(L::VOCT_IN.x, L::VOCT_IN.y), module, Balg::VOCT_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::GATE_IN.x, L::GATE_IN.y), module, Balg::GATE_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::PRESS_IN.x, L::PRESS_IN.y), module, Balg::PRESS_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::COLOR_IN.x, L::COLOR_IN.y), module, Balg::COLOR_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::TREM_IN.x, L::TREM_IN.y), module, Balg::TREM_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::OUT_OUT.x, L::OUT_OUT.y), module, Balg::OUT_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::POLY_OUT.x, L::POLY_OUT.y), module, Balg::POLY_OUTPUT));
	}
};

Model* modelBalg = createModel<Balg, BalgWidget>("Balg");
