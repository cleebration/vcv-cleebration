// Tango – Rhythmus-Generator mit 7 Tango-Mustern (Marcato, Síncopa, 3-3-2, Milonga, Vals, Yumba …).
// TAKT = 16tel (z. B. Takt-Ausgang ×4). Vier Spuren BASS, AKZENT, AKKORD, FÜLL als Gates (folgen dem Takt),
// STÄRKE als Dynamik-CV (0–10 V), ENDE am Taktende. VARIATION streut Verzierungen ein.
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_werk.hpp"
#include "layout/Tango.hpp"

namespace L = layout::tango;

struct Tango : Module {
	enum ParamId { PATTERN_PARAM, VAR_PARAM, PARAMS_LEN };
	enum InputId { CLOCK_INPUT, RESET_INPUT, PATTERN_INPUT, VAR_INPUT, INPUTS_LEN };
	enum OutputId { BASS_OUTPUT, ACCENT_OUTPUT, CHORD_OUTPUT, FILL_OUTPUT, LEVEL_OUTPUT, EOC_OUTPUT, OUTPUTS_LEN };
	enum LightId { ENUMS(LANE_LIGHT, 4), LIGHTS_LEN };

	clee::TangoCore core;
	clee::Schmitt clockTrig, resetTrig;
	dsp::PulseGenerator eocPulse;
	float sinceReset = 1.f;

	Tango() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		std::vector<std::string> namen;
		for (int i = 0; i < clee::TANGO_MUSTER; i++) namen.push_back(clee::tangoMuster(i).name);
		configSwitch(PATTERN_PARAM, 0.f, clee::TANGO_MUSTER - 1, 0.f, "Muster", namen);
		configParam(VAR_PARAM, 0.f, 1.f, 0.2f, "Variation (Verzierungen)", " %", 0.f, 100.f);
		configInput(CLOCK_INPUT, "Takt (16tel)");
		configInput(RESET_INPUT, "Reset (nächster Takt = Schlag 1)");
		configInput(PATTERN_INPUT, "Muster-CV (1 V je Muster)");
		configInput(VAR_INPUT, "Variation-CV (10 V = voll)");
		configOutput(BASS_OUTPUT, "Bass");
		configOutput(ACCENT_OUTPUT, "Akzent (Marcato)");
		configOutput(CHORD_OUTPUT, "Akkord");
		configOutput(FILL_OUTPUT, "Füll (Arrastre, Verzierung)");
		configOutput(LEVEL_OUTPUT, "Stärke (Dynamik, 0–10 V)");
		configOutput(EOC_OUTPUT, "Ende des Takts (Trigger)");
		const char* spur[4] = {"Bass", "Akzent", "Akkord", "Füll"};
		for (int i = 0; i < 4; i++) configLight(LANE_LIGHT + i, spur[i]);
	}

	void onReset() override { core.reset(); }

	void process(const ProcessArgs& args) override {
		int muster = clamp((int) std::round(params[PATTERN_PARAM].getValue() + inputs[PATTERN_INPUT].getVoltage()), 0,
		                   clee::TANGO_MUSTER - 1);
		float var = clamp(params[VAR_PARAM].getValue() + inputs[VAR_INPUT].getVoltage() / 10.f, 0.f, 1.f);

		sinceReset += args.sampleTime;
		if (resetTrig.process(inputs[RESET_INPUT].getVoltage())) {
			core.reset();
			sinceReset = 0.f;
		}
		float clk = inputs[CLOCK_INPUT].getVoltage();
		bool clockHigh = clk >= 1.f;
		if (clockTrig.process(clk) && (sinceReset == 0.f || sinceReset > 1e-3f)) {
			if (core.clock(muster, var)) eocPulse.trigger(1e-3f);
		}
		bool spielt = !core.armed && clockHigh;
		const OutputId out[4] = {BASS_OUTPUT, ACCENT_OUTPUT, CHORD_OUTPUT, FILL_OUTPUT};
		for (int i = 0; i < 4; i++) {
			bool g = spielt && core.hit[i];
			outputs[out[i]].setVoltage(g ? 10.f : 0.f);
			lights[LANE_LIGHT + i].setBrightnessSmooth(g ? 1.f : 0.f, args.sampleTime * 4.f);
		}
		outputs[LEVEL_OUTPUT].setVoltage(10.f * core.staerke);
		outputs[EOC_OUTPUT].setVoltage(eocPulse.process(args.sampleTime) ? 10.f : 0.f);
	}
};

struct TangoWidget : ModuleWidget {
	TangoWidget(Tango* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Tango.svg")));
		using namespace clee;
		addParam(createParamCentered<KnobGrossW>(mm(L::PATTERN_PARAM.x, L::PATTERN_PARAM.y), module, Tango::PATTERN_PARAM));
		addParam(createParamCentered<KnobGrossW>(mm(L::VAR_PARAM.x, L::VAR_PARAM.y), module, Tango::VAR_PARAM));
		addInput(createInputCentered<Buchse>(mm(L::CLOCK_IN.x, L::CLOCK_IN.y), module, Tango::CLOCK_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::RESET_IN.x, L::RESET_IN.y), module, Tango::RESET_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::PATTERN_IN.x, L::PATTERN_IN.y), module, Tango::PATTERN_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::VAR_IN.x, L::VAR_IN.y), module, Tango::VAR_INPUT));
		const L::P lp[4] = {L::LANE1_LIGHT, L::LANE2_LIGHT, L::LANE3_LIGHT, L::LANE4_LIGHT};
		for (int i = 0; i < 4; i++) addChild(createLightCentered<LeuchteW>(mm(lp[i].x, lp[i].y), module, Tango::LANE_LIGHT + i));
		addOutput(createOutputCentered<Buchse>(mm(L::BASS_OUT.x, L::BASS_OUT.y), module, Tango::BASS_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::ACCENT_OUT.x, L::ACCENT_OUT.y), module, Tango::ACCENT_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::CHORD_OUT.x, L::CHORD_OUT.y), module, Tango::CHORD_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::FILL_OUT.x, L::FILL_OUT.y), module, Tango::FILL_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::LEVEL_OUT.x, L::LEVEL_OUT.y), module, Tango::LEVEL_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::EOC_OUT.x, L::EOC_OUT.y), module, Tango::EOC_OUTPUT));
	}
};

Model* modelTango = createModel<Tango, TangoWidget>("Tango");
