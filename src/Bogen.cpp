// Bogen – Hüllkurve ADSR (1 ms … 10 s), Schleife (Auf-Ab-Zyklus, ohne Gate frei laufend), ENDE-Impuls; polyfon
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_dsp.hpp"
#include "layout/Bogen.hpp"

namespace L = layout::bogen;

struct Bogen : Module {
	enum ParamId { ATTACK_PARAM, DECAY_PARAM, SUSTAIN_PARAM, RELEASE_PARAM, LOOP_PARAM, PARAMS_LEN };
	enum InputId { GATE_INPUT, RETRIG_INPUT, INPUTS_LEN };
	enum OutputId { ENV_OUTPUT, EOC_OUTPUT, OUTPUTS_LEN };
	enum LightId { ATTACK_LIGHT, DECAY_LIGHT, SUSTAIN_LIGHT, RELEASE_LIGHT, LOOP_LIGHT, LIGHTS_LEN };

	clee::Adsr env[PORT_MAX_CHANNELS];
	clee::Schmitt gateTrig[PORT_MAX_CHANNELS];
	clee::Schmitt retrigTrig[PORT_MAX_CHANNELS];

	Bogen() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		// Anzeige in Sekunden: 0,001 · 10000^x
		configParam(ATTACK_PARAM, 0.f, 1.f, 0.1f, "Attack", " ms", 10000.f, 1.f);
		configParam(DECAY_PARAM, 0.f, 1.f, 0.4f, "Decay", " ms", 10000.f, 1.f);
		configParam(SUSTAIN_PARAM, 0.f, 1.f, 0.5f, "Sustain", " %", 0.f, 100.f);
		configParam(RELEASE_PARAM, 0.f, 1.f, 0.5f, "Release", " ms", 10000.f, 1.f);
		configSwitch(LOOP_PARAM, 0.f, 1.f, 0.f, "Schleife", {"aus", "an"});
		configInput(GATE_INPUT, "Gate");
		configInput(RETRIG_INPUT, "Neu auslösen (Retrigger)");
		configOutput(ENV_OUTPUT, "Hüllkurve (0–10 V)");
		configOutput(EOC_OUTPUT, "Ende des Zyklus (Trigger)");
		configLight(LOOP_LIGHT, "Schleife");
	}

	void onReset() override {
		for (int c = 0; c < PORT_MAX_CHANNELS; c++) env[c] = clee::Adsr();
	}

	void process(const ProcessArgs& args) override {
		int channels = std::max(1, inputs[GATE_INPUT].getChannels());
		float a = clee::Adsr::timeFromKnob(params[ATTACK_PARAM].getValue());
		float d = clee::Adsr::timeFromKnob(params[DECAY_PARAM].getValue());
		float s = params[SUSTAIN_PARAM].getValue();
		float r = clee::Adsr::timeFromKnob(params[RELEASE_PARAM].getValue());
		bool loop = params[LOOP_PARAM].getValue() > 0.5f;
		bool freeRun = !inputs[GATE_INPUT].isConnected();

		for (int c = 0; c < channels; c++) {
			gateTrig[c].process(inputs[GATE_INPUT].getPolyVoltage(c));
			bool retrig = retrigTrig[c].process(inputs[RETRIG_INPUT].getPolyVoltage(c));
			env[c].process(gateTrig[c].high, retrig, loop, freeRun, a, d, s, r, args.sampleRate);
			outputs[ENV_OUTPUT].setVoltage(10.f * env[c].env, c);
			outputs[EOC_OUTPUT].setVoltage(env[c].eoc() ? 10.f : 0.f, c);
		}
		outputs[ENV_OUTPUT].setChannels(channels);
		outputs[EOC_OUTPUT].setChannels(channels);

		// Leuchten zeigen Stufe von Stimme 1
		clee::Adsr::Stage st = env[0].stage;
		lights[ATTACK_LIGHT].setBrightnessSmooth(st == clee::Adsr::ATTACK, args.sampleTime);
		lights[DECAY_LIGHT].setBrightnessSmooth(st == clee::Adsr::DECAY, args.sampleTime);
		lights[SUSTAIN_LIGHT].setBrightnessSmooth(st == clee::Adsr::SUSTAIN, args.sampleTime);
		lights[RELEASE_LIGHT].setBrightnessSmooth(st == clee::Adsr::RELEASE, args.sampleTime);
		lights[LOOP_LIGHT].setBrightness(loop ? env[0].env : 0.f);
	}
};

struct BogenWidget : ModuleWidget {
	BogenWidget(Bogen* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Bogen.svg")));
		using namespace clee;
		addParam(createParamCentered<KnobGross>(mm(L::ATTACK_PARAM.x, L::ATTACK_PARAM.y), module, Bogen::ATTACK_PARAM));
		addParam(createParamCentered<KnobGross>(mm(L::DECAY_PARAM.x, L::DECAY_PARAM.y), module, Bogen::DECAY_PARAM));
		addParam(createParamCentered<KnobGross>(mm(L::SUSTAIN_PARAM.x, L::SUSTAIN_PARAM.y), module, Bogen::SUSTAIN_PARAM));
		addParam(createParamCentered<KnobGross>(mm(L::RELEASE_PARAM.x, L::RELEASE_PARAM.y), module, Bogen::RELEASE_PARAM));
		addParam(createParamCentered<Taster>(mm(L::LOOP_PARAM.x, L::LOOP_PARAM.y), module, Bogen::LOOP_PARAM));
		addChild(createLightCentered<Leuchte>(mm(L::ATTACK_LIGHT.x, L::ATTACK_LIGHT.y), module, Bogen::ATTACK_LIGHT));
		addChild(createLightCentered<Leuchte>(mm(L::DECAY_LIGHT.x, L::DECAY_LIGHT.y), module, Bogen::DECAY_LIGHT));
		addChild(createLightCentered<Leuchte>(mm(L::SUSTAIN_LIGHT.x, L::SUSTAIN_LIGHT.y), module, Bogen::SUSTAIN_LIGHT));
		addChild(createLightCentered<Leuchte>(mm(L::RELEASE_LIGHT.x, L::RELEASE_LIGHT.y), module, Bogen::RELEASE_LIGHT));
		addChild(createLightCentered<Leuchte>(mm(L::LOOP_LIGHT.x, L::LOOP_LIGHT.y), module, Bogen::LOOP_LIGHT));
		addInput(createInputCentered<Buchse>(mm(L::GATE_IN.x, L::GATE_IN.y), module, Bogen::GATE_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::RETRIG_IN.x, L::RETRIG_IN.y), module, Bogen::RETRIG_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::ENV_OUT.x, L::ENV_OUT.y), module, Bogen::ENV_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::EOC_OUT.x, L::EOC_OUT.y), module, Bogen::EOC_OUTPUT));
	}
};

Model* modelBogen = createModel<Bogen, BogenWidget>("Bogen");
