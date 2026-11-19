// Welle – LFO 0,016–64 Hz mit Sinus, Dreieck, Säge, Rechteck und Form-Morph; ±5 V oder 0–10 V.
// TAKT-Eingang: Tempo folgt dem Takt, der TEMPO-Knopf wählt dann ÷16 … ×16. Polyfon über TEMPO-CV/RESET.
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_zeit.hpp"
#include "layout/Welle.hpp"

namespace L = layout::welle;

// Tempo-Knopf: Anzeige in Hz – oder als Verhältnis, wenn ein Takt anliegt
struct RateQuantity;

struct Welle : Module {
	enum ParamId { RATE_PARAM, MORPH_PARAM, UNI_PARAM, RATE_AMT_PARAM, MORPH_AMT_PARAM, PARAMS_LEN };
	enum InputId { RATE_INPUT, MORPH_INPUT, CLOCK_INPUT, RESET_INPUT, INPUTS_LEN };
	enum OutputId { SIN_OUTPUT, TRI_OUTPUT, SAW_OUTPUT, SQR_OUTPUT, MIX_OUTPUT, OUTPUTS_LEN };
	enum LightId { OUT_LIGHT, UNI_LIGHT, LIGHTS_LEN };

	static constexpr float RATE_MIN = -7.f, RATE_MAX = 5.f;

	clee::WelleCore lfo[PORT_MAX_CHANNELS];
	clee::Schmitt resetTrig[PORT_MAX_CHANNELS];
	clee::Schmitt clockTrig;
	clee::TaktFolger folger;

	// Knopfstellung → Verhältnis-Index (nur im Takt-Modus)
	static int ratioIndex(float v) {
		float t = (v - RATE_MIN) / (RATE_MAX - RATE_MIN);
		return clamp((int) std::round(t * (clee::RATIO_COUNT - 1)), 0, clee::RATIO_COUNT - 1);
	}

	Welle();

	void onReset() override {
		for (int c = 0; c < PORT_MAX_CHANNELS; c++) lfo[c] = clee::WelleCore();
		folger = clee::TaktFolger();
	}

	void process(const ProcessArgs& args) override {
		int channels = std::max(1, std::max(inputs[RATE_INPUT].getChannels(), inputs[RESET_INPUT].getChannels()));
		float rate = params[RATE_PARAM].getValue();
		float rateAmt = params[RATE_AMT_PARAM].getValue();
		float morphKnob = params[MORPH_PARAM].getValue();
		float morphAmt = params[MORPH_AMT_PARAM].getValue();
		bool uni = params[UNI_PARAM].getValue() > 0.5f;

		bool takt = inputs[CLOCK_INPUT].isConnected();
		bool align = false;
		float taktFreq = 0.f;
		if (takt) {
			int r = ratioIndex(rate);
			bool edge = clockTrig.process(inputs[CLOCK_INPUT].getVoltage());
			align = folger.process(args.sampleTime, edge, clee::RATIO_DIV[r]);
			taktFreq = folger.freq() * clee::RATIO_MUL[r] / clee::RATIO_DIV[r];
		}

		for (int c = 0; c < channels; c++) {
			float cv = inputs[RATE_INPUT].getPolyVoltage(c) * rateAmt;
			float freq = takt ? taktFreq * std::pow(2.f, cv) : 2.f * std::pow(2.f, clamp(rate + cv, -10.f, 8.f));
			if (resetTrig[c].process(inputs[RESET_INPUT].getPolyVoltage(c)) || align) lfo[c].phase = 0.f;
			lfo[c].process(freq, args.sampleTime);
			// FORM-CV: 10 V = ganzer Weg (3 Stufen)
			float m = morphKnob + inputs[MORPH_INPUT].getPolyVoltage(c) * morphAmt * 0.3f;
			const float k = 5.f;
			float o = uni ? 5.f : 0.f;  // 0–10 V: um 5 V nach oben verschoben
			outputs[SIN_OUTPUT].setVoltage(k * lfo[c].sin + o, c);
			outputs[TRI_OUTPUT].setVoltage(k * lfo[c].tri + o, c);
			outputs[SAW_OUTPUT].setVoltage(k * lfo[c].saw + o, c);
			outputs[SQR_OUTPUT].setVoltage(k * lfo[c].sqr + o, c);
			outputs[MIX_OUTPUT].setVoltage(k * lfo[c].morph(m) + o, c);
		}
		for (int o = 0; o < OUTPUTS_LEN; o++) outputs[o].setChannels(channels);

		lights[OUT_LIGHT].setBrightness(0.5f + 0.5f * lfo[0].morph(morphKnob));
		lights[UNI_LIGHT].setBrightness(uni ? 1.f : 0.f);
	}
};

struct RateQuantity : ParamQuantity {
	std::string getDisplayValueString() override {
		Welle* w = dynamic_cast<Welle*>(module);
		if (w && w->inputs[Welle::CLOCK_INPUT].isConnected())
			return std::string(clee::RATIO_LABEL[Welle::ratioIndex(getValue())]) + " Takt";
		return string::f("%.3g", 2.f * std::pow(2.f, getValue()));
	}
	std::string getUnit() override {
		Welle* w = dynamic_cast<Welle*>(module);
		if (w && w->inputs[Welle::CLOCK_INPUT].isConnected()) return "";
		return " Hz";
	}
};

Welle::Welle() {
	config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
	configParam<RateQuantity>(RATE_PARAM, RATE_MIN, RATE_MAX, -1.f, "Tempo (mit TAKT: Teiler/Vielfach)");
	configParam(MORPH_PARAM, 0.f, 3.f, 0.f, "Form (Sinus → Dreieck → Säge → Rechteck)");
	configSwitch(UNI_PARAM, 0.f, 1.f, 0.f, "Bereich", {"±5 V", "0–10 V"});
	configParam(RATE_AMT_PARAM, -1.f, 1.f, 1.f, "Tempo-CV-Tiefe", " %", 0.f, 100.f);
	configParam(MORPH_AMT_PARAM, -1.f, 1.f, 0.f, "Form-CV-Tiefe", " %", 0.f, 100.f);
	configInput(RATE_INPUT, "Tempo-CV (1 V/Oktave)");
	configInput(MORPH_INPUT, "Form-CV");
	configInput(CLOCK_INPUT, "Takt (Tempo folgt dem Takt)");
	configInput(RESET_INPUT, "Reset (Phase auf Anfang)");
	configOutput(SIN_OUTPUT, "Sinus");
	configOutput(TRI_OUTPUT, "Dreieck");
	configOutput(SAW_OUTPUT, "Sägezahn");
	configOutput(SQR_OUTPUT, "Rechteck");
	configOutput(MIX_OUTPUT, "Welle (Form-Knopf)");
}

struct WelleWidget : ModuleWidget {
	WelleWidget(Welle* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Welle.svg")));
		using namespace clee;
		addParam(createParamCentered<KnobGrossZ>(mm(L::RATE_PARAM.x, L::RATE_PARAM.y), module, Welle::RATE_PARAM));
		addParam(createParamCentered<KnobGrossZ>(mm(L::MORPH_PARAM.x, L::MORPH_PARAM.y), module, Welle::MORPH_PARAM));
		addParam(createParamCentered<TasterZ>(mm(L::UNI_PARAM.x, L::UNI_PARAM.y), module, Welle::UNI_PARAM));
		addParam(createParamCentered<Trimmer>(mm(L::RATE_AMT_PARAM.x, L::RATE_AMT_PARAM.y), module, Welle::RATE_AMT_PARAM));
		addParam(createParamCentered<Trimmer>(mm(L::MORPH_AMT_PARAM.x, L::MORPH_AMT_PARAM.y), module, Welle::MORPH_AMT_PARAM));
		addChild(createLightCentered<LeuchteZ>(mm(L::OUT_LIGHT.x, L::OUT_LIGHT.y), module, Welle::OUT_LIGHT));
		addChild(createLightCentered<LeuchteZ>(mm(L::UNI_LIGHT.x, L::UNI_LIGHT.y), module, Welle::UNI_LIGHT));
		addInput(createInputCentered<Buchse>(mm(L::RATE_IN.x, L::RATE_IN.y), module, Welle::RATE_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::MORPH_IN.x, L::MORPH_IN.y), module, Welle::MORPH_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::CLOCK_IN.x, L::CLOCK_IN.y), module, Welle::CLOCK_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::RESET_IN.x, L::RESET_IN.y), module, Welle::RESET_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::SIN_OUT.x, L::SIN_OUT.y), module, Welle::SIN_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::TRI_OUT.x, L::TRI_OUT.y), module, Welle::TRI_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::SAW_OUT.x, L::SAW_OUT.y), module, Welle::SAW_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::SQR_OUT.x, L::SQR_OUT.y), module, Welle::SQR_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::MIX_OUT.x, L::MIX_OUT.y), module, Welle::MIX_OUTPUT));
	}
};

Model* modelWelle = createModel<Welle, WelleWidget>("Welle");
