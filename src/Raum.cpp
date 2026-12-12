// Raum – Stereo-Hall (8-fach-Rückkopplungsnetz): GRÖSSE, NACHHALL 0,3–20 s, DÄMPFUNG (Höhen), VORZEIT 0–200 ms,
// BREITE (mono → breit) und MISCHUNG. Rechter Eingang offen = links.
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_klang.hpp"
#include "layout/Raum.hpp"

namespace L = layout::raum;

struct Raum : Module {
	enum ParamId { SIZE_PARAM, DECAY_PARAM, DAMP_PARAM, PRE_PARAM, WIDTH_PARAM, MIX_PARAM, PARAMS_LEN };
	enum InputId { L_INPUT, R_INPUT, DECAY_INPUT, MIX_INPUT, INPUTS_LEN };
	enum OutputId { L_OUTPUT, R_OUTPUT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	clee::RaumKern kern;
	float sr = 0.f;

	Raum() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(SIZE_PARAM, 0.f, 1.f, 0.5f, "Größe", " %", 0.f, 100.f);
		configParam(DECAY_PARAM, 0.f, 1.f, 0.45f, "Nachhall", " s", 66.f, 0.3f);
		configParam(DAMP_PARAM, 0.f, 1.f, 0.4f, "Dämpfung (Höhen)", " %", 0.f, 100.f);
		configParam(PRE_PARAM, 0.f, 1.f, 0.1f, "Vorzeit", " ms", 0.f, 200.f);
		configParam(WIDTH_PARAM, 0.f, 1.f, 1.f, "Breite", " %", 0.f, 100.f);
		configParam(MIX_PARAM, 0.f, 1.f, 0.25f, "Mischung (trocken → nur Hall)", " %", 0.f, 100.f);
		configInput(L_INPUT, "Eingang links");
		configInput(R_INPUT, "Eingang rechts (offen = links)");
		configInput(DECAY_INPUT, "Nachhall-CV (10 V = voll)");
		configInput(MIX_INPUT, "Mischung-CV (10 V = voll)");
		configOutput(L_OUTPUT, "Ausgang links");
		configOutput(R_OUTPUT, "Ausgang rechts");
		configBypass(L_INPUT, L_OUTPUT);
		configBypass(R_INPUT, R_OUTPUT);
	}

	void process(const ProcessArgs& args) override {
		if (sr != args.sampleRate) {
			kern.init(args.sampleRate);
			sr = args.sampleRate;
		}
		float inL = inputs[L_INPUT].getVoltage() / 5.f;
		float inR = inputs[R_INPUT].isConnected() ? inputs[R_INPUT].getVoltage() / 5.f : inL;
		float nh = clamp(params[DECAY_PARAM].getValue() + inputs[DECAY_INPUT].getVoltage() / 10.f, 0.f, 1.f);
		float mix = clamp(params[MIX_PARAM].getValue() + inputs[MIX_INPUT].getVoltage() / 10.f, 0.f, 1.f);
		float wl, wr;
		kern.process(inL, inR, params[SIZE_PARAM].getValue(), nh, params[DAMP_PARAM].getValue(), params[PRE_PARAM].getValue(),
		             params[WIDTH_PARAM].getValue(), wl, wr);
		outputs[L_OUTPUT].setVoltage(clamp(5.f * (inL * (1.f - mix) + wl * mix), -12.f, 12.f));
		outputs[R_OUTPUT].setVoltage(clamp(5.f * (inR * (1.f - mix) + wr * mix), -12.f, 12.f));
	}
};

struct RaumWidget : ModuleWidget {
	RaumWidget(Raum* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Raum.svg")));
		using namespace clee;
		addParam(createParamCentered<KnobGrossK>(mm(L::SIZE_PARAM.x, L::SIZE_PARAM.y), module, Raum::SIZE_PARAM));
		addParam(createParamCentered<KnobGrossK>(mm(L::DECAY_PARAM.x, L::DECAY_PARAM.y), module, Raum::DECAY_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::DAMP_PARAM.x, L::DAMP_PARAM.y), module, Raum::DAMP_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::PRE_PARAM.x, L::PRE_PARAM.y), module, Raum::PRE_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::WIDTH_PARAM.x, L::WIDTH_PARAM.y), module, Raum::WIDTH_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::MIX_PARAM.x, L::MIX_PARAM.y), module, Raum::MIX_PARAM));
		addInput(createInputCentered<Buchse>(mm(L::L_IN.x, L::L_IN.y), module, Raum::L_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::R_IN.x, L::R_IN.y), module, Raum::R_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::DECAY_IN.x, L::DECAY_IN.y), module, Raum::DECAY_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::MIX_IN.x, L::MIX_IN.y), module, Raum::MIX_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::L_OUT.x, L::L_OUT.y), module, Raum::L_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::R_OUT.x, L::R_OUT.y), module, Raum::R_OUTPUT));
	}
};

Model* modelRaum = createModel<Raum, RaumWidget>("Raum");
