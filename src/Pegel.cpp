// Pegel – 4 VCAs + Mischer. CV-Buchse ohne Kabel = 10 V (Knopf wirkt allein). Einzel-Ausgänge + Summe; polyfon
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_dsp.hpp"
#include "layout/Pegel.hpp"

namespace L = layout::pegel;

struct Pegel : Module {
	static const int N = 4;
	enum ParamId { ENUMS(LEVEL_PARAM, N), MASTER_PARAM, PARAMS_LEN };
	enum InputId { ENUMS(IN_INPUT, N), ENUMS(CV_INPUT, N), INPUTS_LEN };
	enum OutputId { ENUMS(OUT_OUTPUT, N), MIX_OUTPUT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	Pegel() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		for (int i = 0; i < N; i++) {
			std::string n = std::to_string(i + 1);
			configParam(LEVEL_PARAM + i, 0.f, 1.f, 1.f, "Pegel " + n, " %", 0.f, 100.f);
			configInput(IN_INPUT + i, "Eingang " + n);
			configInput(CV_INPUT + i, "Pegel-CV " + n + " (0–10 V, offen = 10 V)");
			configOutput(OUT_OUTPUT + i, "Ausgang " + n);
			configBypass(IN_INPUT + i, OUT_OUTPUT + i);
		}
		configParam(MASTER_PARAM, 0.f, 1.f, 1.f, "Summe", " %", 0.f, 100.f);
		configOutput(MIX_OUTPUT, "Mix (Summe aller Kanäle)");
	}

	void process(const ProcessArgs& args) override {
		float mix[PORT_MAX_CHANNELS] = {};
		int mixChannels = 1;
		for (int i = 0; i < N; i++) {
			int channels = std::max(inputs[IN_INPUT + i].getChannels(), 1);
			float knob = params[LEVEL_PARAM + i].getValue();
			for (int c = 0; c < channels; c++) {
				float cv = inputs[CV_INPUT + i].isConnected() ? inputs[CV_INPUT + i].getPolyVoltage(c) : 10.f;
				float v = inputs[IN_INPUT + i].getVoltage(c) * clee::vcaGain(knob, cv);
				outputs[OUT_OUTPUT + i].setVoltage(v, c);
				mix[c] += v;
			}
			outputs[OUT_OUTPUT + i].setChannels(channels);
			if (inputs[IN_INPUT + i].isConnected()) mixChannels = std::max(mixChannels, channels);
		}
		float master = params[MASTER_PARAM].getValue();
		master *= master;
		for (int c = 0; c < mixChannels; c++) outputs[MIX_OUTPUT].setVoltage(clamp(mix[c] * master, -12.f, 12.f), c);
		outputs[MIX_OUTPUT].setChannels(mixChannels);
	}
};

struct PegelWidget : ModuleWidget {
	PegelWidget(Pegel* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Pegel.svg")));
		using namespace clee;
		const L::P ins[4] = {L::IN1_IN, L::IN2_IN, L::IN3_IN, L::IN4_IN};
		const L::P cvs[4] = {L::CV1_IN, L::CV2_IN, L::CV3_IN, L::CV4_IN};
		const L::P lev[4] = {L::LEVEL1_PARAM, L::LEVEL2_PARAM, L::LEVEL3_PARAM, L::LEVEL4_PARAM};
		const L::P outs[4] = {L::OUT1_OUT, L::OUT2_OUT, L::OUT3_OUT, L::OUT4_OUT};
		for (int i = 0; i < Pegel::N; i++) {
			addInput(createInputCentered<Buchse>(mm(ins[i].x, ins[i].y), module, Pegel::IN_INPUT + i));
			addInput(createInputCentered<Buchse>(mm(cvs[i].x, cvs[i].y), module, Pegel::CV_INPUT + i));
			addParam(createParamCentered<clee::Knob>(mm(lev[i].x, lev[i].y), module, Pegel::LEVEL_PARAM + i));
			addOutput(createOutputCentered<Buchse>(mm(outs[i].x, outs[i].y), module, Pegel::OUT_OUTPUT + i));
		}
		addParam(createParamCentered<KnobGross>(mm(L::MASTER_PARAM.x, L::MASTER_PARAM.y), module, Pegel::MASTER_PARAM));
		addOutput(createOutputCentered<Buchse>(mm(L::MIX_OUT.x, L::MIX_OUT.y), module, Pegel::MIX_OUTPUT));
	}
};

Model* modelPegel = createModel<Pegel, PegelWidget>("Pegel");
