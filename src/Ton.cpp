// Ton – Oszillator: Sinus, Dreieck, Säge, Rechteck + stufenloser Formwechsel, polyfon (16 Stimmen)
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_dsp.hpp"
#include "layout/Ton.hpp"

namespace L = layout::ton;

struct Ton : Module {
	enum ParamId { FREQ_PARAM, FINE_PARAM, MORPH_PARAM, PW_PARAM, FM_AMT_PARAM, PWM_AMT_PARAM, MORPH_AMT_PARAM, PARAMS_LEN };
	enum InputId { VOCT_INPUT, SYNC_INPUT, FM_INPUT, PWM_INPUT, MORPH_INPUT, INPUTS_LEN };
	enum OutputId { SIN_OUTPUT, TRI_OUTPUT, SAW_OUTPUT, SQR_OUTPUT, MIX_OUTPUT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	clee::ToneOsc osc[PORT_MAX_CHANNELS];
	clee::Schmitt syncTrig[PORT_MAX_CHANNELS];

	Ton() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(FREQ_PARAM, -4.f, 4.f, 0.f, "Frequenz", " Hz", 2.f, clee::FREQ_C4_HZ);
		configParam(FINE_PARAM, -1.f, 1.f, 0.f, "Feinstimmung", " Halbtöne");
		configParam(MORPH_PARAM, 0.f, 3.f, 0.f, "Form (Sinus → Dreieck → Säge → Rechteck)");
		configParam(PW_PARAM, 0.03f, 0.97f, 0.5f, "Pulsbreite", " %", 0.f, 100.f);
		configParam(FM_AMT_PARAM, -1.f, 1.f, 0.f, "FM-Tiefe", " %", 0.f, 100.f);
		configParam(PWM_AMT_PARAM, -1.f, 1.f, 0.f, "PWM-Tiefe", " %", 0.f, 100.f);
		configParam(MORPH_AMT_PARAM, -1.f, 1.f, 0.f, "Form-CV-Tiefe", " %", 0.f, 100.f);
		configInput(VOCT_INPUT, "Tonhöhe 1 V/Oktave");
		configInput(SYNC_INPUT, "Sync (harte Synchronisation)");
		configInput(FM_INPUT, "Frequenzmodulation (exponentiell)");
		configInput(PWM_INPUT, "Pulsbreiten-Modulation");
		configInput(MORPH_INPUT, "Form-CV");
		configOutput(SIN_OUTPUT, "Sinus");
		configOutput(TRI_OUTPUT, "Dreieck");
		configOutput(SAW_OUTPUT, "Sägezahn");
		configOutput(SQR_OUTPUT, "Rechteck");
		configOutput(MIX_OUTPUT, "Form-Mix");
	}

	void onReset() override {
		for (int c = 0; c < PORT_MAX_CHANNELS; c++) osc[c] = clee::ToneOsc();
	}

	void process(const ProcessArgs& args) override {
		int channels = std::max(1, inputs[VOCT_INPUT].getChannels());
		float freqParam = params[FREQ_PARAM].getValue() + params[FINE_PARAM].getValue() / 12.f;
		float fmAmt = params[FM_AMT_PARAM].getValue();
		float pwParam = params[PW_PARAM].getValue();
		float pwmAmt = params[PWM_AMT_PARAM].getValue();
		float morphParam = params[MORPH_PARAM].getValue();
		float morphAmt = params[MORPH_AMT_PARAM].getValue();

		for (int c = 0; c < channels; c++) {
			float pitch = freqParam + inputs[VOCT_INPUT].getPolyVoltage(c) + fmAmt * inputs[FM_INPUT].getPolyVoltage(c);
			float freq = clee::FREQ_C4_HZ * std::pow(2.f, clamp(pitch, -10.f, 10.f));
			float pw = pwParam + pwmAmt * inputs[PWM_INPUT].getPolyVoltage(c) / 10.f;
			bool sync = inputs[SYNC_INPUT].isConnected() && syncTrig[c].process(inputs[SYNC_INPUT].getPolyVoltage(c));
			osc[c].process(freq, args.sampleRate, pw, sync);

			float morph = morphParam + morphAmt * inputs[MORPH_INPUT].getPolyVoltage(c) * 0.3f;
			outputs[SIN_OUTPUT].setVoltage(5.f * osc[c].sin, c);
			outputs[TRI_OUTPUT].setVoltage(5.f * osc[c].tri, c);
			outputs[SAW_OUTPUT].setVoltage(5.f * osc[c].saw, c);
			outputs[SQR_OUTPUT].setVoltage(5.f * osc[c].sqr, c);
			outputs[MIX_OUTPUT].setVoltage(5.f * osc[c].morph(morph), c);
		}
		for (int o = 0; o < OUTPUTS_LEN; o++) outputs[o].setChannels(channels);
	}
};

struct TonWidget : ModuleWidget {
	TonWidget(Ton* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Ton.svg")));
		using namespace clee;
		addParam(createParamCentered<KnobGross>(mm(L::FREQ_PARAM.x, L::FREQ_PARAM.y), module, Ton::FREQ_PARAM));
		addParam(createParamCentered<KnobGross>(mm(L::MORPH_PARAM.x, L::MORPH_PARAM.y), module, Ton::MORPH_PARAM));
		addParam(createParamCentered<clee::Knob>(mm(L::FINE_PARAM.x, L::FINE_PARAM.y), module, Ton::FINE_PARAM));
		addParam(createParamCentered<clee::Knob>(mm(L::PW_PARAM.x, L::PW_PARAM.y), module, Ton::PW_PARAM));
		addParam(createParamCentered<Trimmer>(mm(L::FM_AMT_PARAM.x, L::FM_AMT_PARAM.y), module, Ton::FM_AMT_PARAM));
		addParam(createParamCentered<Trimmer>(mm(L::PWM_AMT_PARAM.x, L::PWM_AMT_PARAM.y), module, Ton::PWM_AMT_PARAM));
		addParam(createParamCentered<Trimmer>(mm(L::MORPH_AMT_PARAM.x, L::MORPH_AMT_PARAM.y), module, Ton::MORPH_AMT_PARAM));
		addInput(createInputCentered<Buchse>(mm(L::VOCT_IN.x, L::VOCT_IN.y), module, Ton::VOCT_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::SYNC_IN.x, L::SYNC_IN.y), module, Ton::SYNC_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::FM_IN.x, L::FM_IN.y), module, Ton::FM_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::PWM_IN.x, L::PWM_IN.y), module, Ton::PWM_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::MORPH_IN.x, L::MORPH_IN.y), module, Ton::MORPH_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::MIX_OUT.x, L::MIX_OUT.y), module, Ton::MIX_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::SIN_OUT.x, L::SIN_OUT.y), module, Ton::SIN_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::TRI_OUT.x, L::TRI_OUT.y), module, Ton::TRI_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::SAW_OUT.x, L::SAW_OUT.y), module, Ton::SAW_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::SQR_OUT.x, L::SQR_OUT.y), module, Ton::SQR_OUTPUT));
	}
};

Model* modelTon = createModel<Ton, TonWidget>("Ton");
