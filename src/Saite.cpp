// Saite – gezupfte oder gestrichene Saite (Karplus-Strong), abgestimmt als Kontrabass: ZUPFEN (Trigger) mit STÄRKE,
// BOGEN (Knopf + Eingang 0–10 V) für gestrichenen Dauerton, DAUER, HELLIGKEIT, ANSCHLAG (Ort auf der Saite),
// KÖRPER (Resonanzen eines Kontrabasses). Polyfon; AUS = Summe, ALLE = polyfon.
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_klang.hpp"
#include "layout/Saite.hpp"

namespace L = layout::saite;

struct Saite : Module {
	enum ParamId { DECAY_PARAM, BRIGHT_PARAM, OCT_PARAM, POS_PARAM, BODY_PARAM, BOW_PARAM, PARAMS_LEN };
	enum InputId { VOCT_INPUT, PLUCK_INPUT, BOW_INPUT, DECAY_INPUT, VEL_INPUT, INPUTS_LEN };
	enum OutputId { OUT_OUTPUT, POLY_OUTPUT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	clee::SaiteStimme stimme[PORT_MAX_CHANNELS];
	clee::Schmitt zupf[PORT_MAX_CHANNELS];
	float sr = 0.f;

	Saite() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(DECAY_PARAM, 0.f, 1.f, 0.55f, "Dauer (Nachklingen)", " s", 40.f, 0.3f);
		configParam(BRIGHT_PARAM, 0.f, 1.f, 0.45f, "Helligkeit", " %", 0.f, 100.f);
		configSwitch(OCT_PARAM, -3.f, 1.f, -2.f, "Oktave", {"-3", "-2 (Kontrabass)", "-1", "0", "+1"});
		configParam(POS_PARAM, 0.02f, 0.5f, 0.15f, "Anschlag (Ort auf der Saite: Steg → Mitte)", " %", 0.f, 100.f);
		configParam(BODY_PARAM, 0.f, 1.f, 0.5f, "Körper (Kontrabass-Resonanzen)", " %", 0.f, 100.f);
		configParam(BOW_PARAM, 0.f, 1.f, 0.f, "Bogen (gestrichener Dauerton)", " %", 0.f, 100.f);
		configInput(VOCT_INPUT, "Tonhöhe (1 V/Oktave)");
		configInput(PLUCK_INPUT, "Zupfen (Trigger)");
		configInput(BOW_INPUT, "Bogen (0–10 V, Gate = streichen)");
		configInput(DECAY_INPUT, "Dauer-CV (10 V = voll)");
		configInput(VEL_INPUT, "Stärke beim Zupfen (0–10 V; offen = voll)");
		configOutput(OUT_OUTPUT, "Summe (mono)");
		configOutput(POLY_OUTPUT, "Alle Stimmen (polyfon)");
	}

	void onSampleRateChange(const SampleRateChangeEvent& e) override {
		for (int c = 0; c < PORT_MAX_CHANNELS; c++) stimme[c].init(e.sampleRate);
		sr = e.sampleRate;
	}
	void onReset() override {
		for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
			stimme[c] = clee::SaiteStimme();
			if (sr > 0.f) stimme[c].init(sr);
		}
	}

	void process(const ProcessArgs& args) override {
		if (sr != args.sampleRate) {
			for (int c = 0; c < PORT_MAX_CHANNELS; c++) stimme[c].init(args.sampleRate);
			sr = args.sampleRate;
		}
		int ch = std::max(1, std::max(inputs[VOCT_INPUT].getChannels(), inputs[PLUCK_INPUT].getChannels()));
		float okt = std::round(params[OCT_PARAM].getValue());
		float dauer = clamp(params[DECAY_PARAM].getValue() + inputs[DECAY_INPUT].getVoltage() / 10.f, 0.f, 1.f);
		float hell = params[BRIGHT_PARAM].getValue();
		float pos = params[POS_PARAM].getValue();
		float koerper = params[BODY_PARAM].getValue();
		float summe = 0.f;
		for (int c = 0; c < ch; c++) {
			float voct = inputs[VOCT_INPUT].getPolyVoltage(c) + okt;
			float f = clee::FREQ_C4_HZ * std::pow(2.f, clamp(voct, -5.f, 5.f));
			if (zupf[c].process(inputs[PLUCK_INPUT].getPolyVoltage(c))) {
				float st = inputs[VEL_INPUT].isConnected() ? clamp(inputs[VEL_INPUT].getPolyVoltage(c) / 10.f, 0.f, 1.f) : 1.f;
				stimme[c].zupfen(f, hell, pos, st, args.sampleRate);
			}
			float bogen = clamp(params[BOW_PARAM].getValue() + inputs[BOW_INPUT].getPolyVoltage(c) / 10.f, 0.f, 1.f);
			float y = stimme[c].process(f, dauer, hell, bogen, koerper, args.sampleRate);
			outputs[POLY_OUTPUT].setVoltage(clamp(5.f * y, -12.f, 12.f), c);
			summe += y;
		}
		outputs[POLY_OUTPUT].setChannels(ch);
		outputs[OUT_OUTPUT].setVoltage(clamp(5.f * summe / std::sqrt((float) ch), -12.f, 12.f));
	}
};

struct SaiteWidget : ModuleWidget {
	SaiteWidget(Saite* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Saite.svg")));
		using namespace clee;
		addParam(createParamCentered<KnobGrossK>(mm(L::DECAY_PARAM.x, L::DECAY_PARAM.y), module, Saite::DECAY_PARAM));
		addParam(createParamCentered<KnobGrossK>(mm(L::BRIGHT_PARAM.x, L::BRIGHT_PARAM.y), module, Saite::BRIGHT_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::OCT_PARAM.x, L::OCT_PARAM.y), module, Saite::OCT_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::POS_PARAM.x, L::POS_PARAM.y), module, Saite::POS_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::BODY_PARAM.x, L::BODY_PARAM.y), module, Saite::BODY_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::BOW_PARAM.x, L::BOW_PARAM.y), module, Saite::BOW_PARAM));
		addInput(createInputCentered<Buchse>(mm(L::VOCT_IN.x, L::VOCT_IN.y), module, Saite::VOCT_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::PLUCK_IN.x, L::PLUCK_IN.y), module, Saite::PLUCK_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::BOW_IN.x, L::BOW_IN.y), module, Saite::BOW_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::DECAY_IN.x, L::DECAY_IN.y), module, Saite::DECAY_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::VEL_IN.x, L::VEL_IN.y), module, Saite::VEL_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::OUT_OUT.x, L::OUT_OUT.y), module, Saite::OUT_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::POLY_OUT.x, L::POLY_OUT.y), module, Saite::POLY_OUTPUT));
	}
};

Model* modelSaite = createModel<Saite, SaiteWidget>("Saite");
