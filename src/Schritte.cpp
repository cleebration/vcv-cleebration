// Schritte – 8-Schritt-Sequencer: je Schritt Spannung + Gate an/aus; LÄNGE 1–8, RICHTUNG vor/rück/pendel/zufall,
// BEREICH 1/2/5/10 V. Ausgänge CV, GATE (folgt dem Takt), TRIG (1 ms), ENDE (Durchlauf fertig).
// Reset nach VCV-Norm: der nächste Takt spielt Schritt 1.
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_zeit.hpp"
#include "layout/Schritte.hpp"

namespace L = layout::schritte;

static const float BEREICH_V[4] = {1.f, 2.f, 5.f, 10.f};

struct Schritte : Module {
	static const int N = 8;
	enum ParamId { ENUMS(CV_PARAM, N), ENUMS(GATE_PARAM, N), LENGTH_PARAM, DIR_PARAM, RANGE_PARAM, PARAMS_LEN };
	enum InputId { CLOCK_INPUT, RESET_INPUT, INPUTS_LEN };
	enum OutputId { CV_OUTPUT, GATE_OUTPUT, TRIG_OUTPUT, EOC_OUTPUT, OUTPUTS_LEN };
	enum LightId { ENUMS(STEP_LIGHT, N), LIGHTS_LEN };

	clee::SchritteCore core;
	clee::Schmitt clockTrig, resetTrig;
	dsp::PulseGenerator trigPulse, eocPulse;
	float sinceReset = 1.f;

	Schritte();

	float range() { return BEREICH_V[clamp((int) std::round(params[RANGE_PARAM].getValue()), 0, 3)]; }

	void onReset() override {
		core.reset();
	}

	void process(const ProcessArgs& args) override {
		int length = (int) std::round(params[LENGTH_PARAM].getValue());
		int dir = clamp((int) std::round(params[DIR_PARAM].getValue()), 0, 3);

		sinceReset += args.sampleTime;
		if (resetTrig.process(inputs[RESET_INPUT].getVoltage())) {
			core.reset();
			sinceReset = 0.f;
		}
		bool clockHigh = inputs[CLOCK_INPUT].getVoltage() >= 1.f;
		bool edge = clockTrig.process(inputs[CLOCK_INPUT].getVoltage());
		// Takt, der gleichzeitig mit dem Reset kommt, zählt; danach 1 ms Sperre gegen Prellen
		if (edge && (sinceReset == 0.f || sinceReset > 1e-3f)) {
			if (core.clock(length, dir)) eocPulse.trigger(1e-3f);
			if (params[GATE_PARAM + core.shown(length, dir)].getValue() > 0.5f) trigPulse.trigger(1e-3f);
		}

		int s = core.shown(length, dir);
		bool gateOn = params[GATE_PARAM + s].getValue() > 0.5f;
		outputs[CV_OUTPUT].setVoltage(params[CV_PARAM + s].getValue() * range());
		outputs[GATE_OUTPUT].setVoltage(gateOn && clockHigh && !core.armed ? 10.f : 0.f);
		outputs[TRIG_OUTPUT].setVoltage(trigPulse.process(args.sampleTime) ? 10.f : 0.f);
		outputs[EOC_OUTPUT].setVoltage(eocPulse.process(args.sampleTime) ? 10.f : 0.f);

		for (int i = 0; i < N; i++) {
			float b = (i == s) ? 1.f : (i < clamp(length, 1, N) ? 0.12f : 0.f);
			lights[STEP_LIGHT + i].setBrightness(b);
		}
	}
};

// Schritt-Knopf: zeigt Volt und Note (abhängig vom BEREICH)
struct StufeQuantity : ParamQuantity {
	std::string getDisplayValueString() override {
		Schritte* m = dynamic_cast<Schritte*>(module);
		float r = m ? m->range() : 2.f;
		float v = getValue() * r;
		char n[8];
		clee::noteName(v, n, sizeof(n));
		return string::f("%.3f V (%s)", v, n);
	}
	std::string getUnit() override { return ""; }
};

Schritte::Schritte() {
	config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
	// Startwerte: kleine Melodie (C-Dur-Dreiklang auf/ab bei Bereich 2 V)
	const float startCv[N] = {0.f, 2.f / 12, 4.f / 12, 7.f / 12, 12.f / 12, 7.f / 12, 4.f / 12, 2.f / 12};
	for (int i = 0; i < N; i++) {
		std::string n = std::to_string(i + 1);
		configParam<StufeQuantity>(CV_PARAM + i, 0.f, 1.f, startCv[i] / 2.f, "Schritt " + n);
		configSwitch(GATE_PARAM + i, 0.f, 1.f, 1.f, "Gate Schritt " + n, {"aus", "an"});
		configLight(STEP_LIGHT + i, "Schritt " + n);
	}
	configSwitch(LENGTH_PARAM, 1.f, 8.f, 8.f, "Länge", {"1", "2", "3", "4", "5", "6", "7", "8"});
	configSwitch(DIR_PARAM, 0.f, 3.f, 0.f, "Richtung", {"vorwärts", "rückwärts", "pendeln", "zufällig"});
	configSwitch(RANGE_PARAM, 0.f, 3.f, 1.f, "Bereich", {"1 V (1 Oktave)", "2 V (2 Oktaven)", "5 V", "10 V"});
	configInput(CLOCK_INPUT, "Takt");
	configInput(RESET_INPUT, "Reset (nächster Takt = Schritt 1)");
	configOutput(CV_OUTPUT, "Spannung (Tonhöhe)");
	configOutput(GATE_OUTPUT, "Gate (folgt dem Takt)");
	configOutput(TRIG_OUTPUT, "Trigger je aktivem Schritt");
	configOutput(EOC_OUTPUT, "Ende des Durchlaufs (Trigger)");
}

struct SchritteWidget : ModuleWidget {
	SchritteWidget(Schritte* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Schritte.svg")));
		using namespace clee;
		const L::P cvP[8] = {L::CV1_PARAM, L::CV2_PARAM, L::CV3_PARAM, L::CV4_PARAM,
		                     L::CV5_PARAM, L::CV6_PARAM, L::CV7_PARAM, L::CV8_PARAM};
		const L::P gP[8] = {L::GATE1_PARAM, L::GATE2_PARAM, L::GATE3_PARAM, L::GATE4_PARAM,
		                    L::GATE5_PARAM, L::GATE6_PARAM, L::GATE7_PARAM, L::GATE8_PARAM};
		const L::P lP[8] = {L::STEP1_LIGHT, L::STEP2_LIGHT, L::STEP3_LIGHT, L::STEP4_LIGHT,
		                    L::STEP5_LIGHT, L::STEP6_LIGHT, L::STEP7_LIGHT, L::STEP8_LIGHT};
		for (int i = 0; i < Schritte::N; i++) {
			addParam(createParamCentered<KnobZ>(mm(cvP[i].x, cvP[i].y), module, Schritte::CV_PARAM + i));
			addParam(createParamCentered<TasterZ>(mm(gP[i].x, gP[i].y), module, Schritte::GATE_PARAM + i));
			addChild(createLightCentered<LeuchteZ>(mm(lP[i].x, lP[i].y), module, Schritte::STEP_LIGHT + i));
		}
		addParam(createParamCentered<KnobZ>(mm(L::LENGTH_PARAM.x, L::LENGTH_PARAM.y), module, Schritte::LENGTH_PARAM));
		addParam(createParamCentered<KnobModusZ>(mm(L::DIR_PARAM.x, L::DIR_PARAM.y), module, Schritte::DIR_PARAM));
		addParam(createParamCentered<KnobModusZ>(mm(L::RANGE_PARAM.x, L::RANGE_PARAM.y), module, Schritte::RANGE_PARAM));
		addInput(createInputCentered<Buchse>(mm(L::CLOCK_IN.x, L::CLOCK_IN.y), module, Schritte::CLOCK_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::RESET_IN.x, L::RESET_IN.y), module, Schritte::RESET_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::CV_OUT.x, L::CV_OUT.y), module, Schritte::CV_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::GATE_OUT.x, L::GATE_OUT.y), module, Schritte::GATE_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::TRIG_OUT.x, L::TRIG_OUT.y), module, Schritte::TRIG_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::EOC_OUT.x, L::EOC_OUT.y), module, Schritte::EOC_OUTPUT));
	}
};

Model* modelSchritte = createModel<Schritte, SchritteWidget>("Schritte");
