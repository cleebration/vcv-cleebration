// Sieb – Filter: Tiefpass 24 dB (Ladder), Tiefpass 12 dB, Bandpass, Hochpass; Resonanz bis Selbstoszillation; polyfon
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_dsp.hpp"
#include "layout/Sieb.hpp"

namespace L = layout::sieb;

struct Sieb : Module {
	enum ParamId { FREQ_PARAM, RES_PARAM, DRIVE_PARAM, MODE_PARAM, FM_AMT_PARAM, RES_AMT_PARAM, PARAMS_LEN };
	enum InputId { IN_INPUT, VOCT_INPUT, FM_INPUT, RES_INPUT, DRIVE_INPUT, INPUTS_LEN };
	enum OutputId { OUT_OUTPUT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	clee::Filter filter[PORT_MAX_CHANNELS];

	Sieb() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		// 0..1 → 20 Hz .. 20 kHz
		configParam(FREQ_PARAM, 0.f, 1.f, 0.5f, "Grenzfrequenz", " Hz", 1000.f, 20.f);
		configParam(RES_PARAM, 0.f, 1.f, 0.f, "Resonanz", " %", 0.f, 100.f);
		configParam(DRIVE_PARAM, 0.f, 1.f, 0.f, "Drive", " %", 0.f, 100.f);
		configSwitch(MODE_PARAM, 0.f, 3.f, 0.f, "Modus", {"Tiefpass 24 dB", "Tiefpass 12 dB", "Bandpass", "Hochpass"});
		configParam(FM_AMT_PARAM, -1.f, 1.f, 0.f, "FM-Tiefe", " %", 0.f, 100.f);
		configParam(RES_AMT_PARAM, -1.f, 1.f, 0.f, "Resonanz-CV-Tiefe", " %", 0.f, 100.f);
		configInput(IN_INPUT, "Audio");
		configInput(VOCT_INPUT, "Grenzfrequenz 1 V/Oktave");
		configInput(FM_INPUT, "Frequenzmodulation");
		configInput(RES_INPUT, "Resonanz-CV");
		configInput(DRIVE_INPUT, "Drive-CV (0–10 V)");
		configOutput(OUT_OUTPUT, "Audio");
		configBypass(IN_INPUT, OUT_OUTPUT);
	}

	void process(const ProcessArgs& args) override {
		int channels = std::max(1, std::max(inputs[IN_INPUT].getChannels(), inputs[VOCT_INPUT].getChannels()));
		float freqParam = params[FREQ_PARAM].getValue();
		float resParam = params[RES_PARAM].getValue();
		float driveParam = params[DRIVE_PARAM].getValue();
		int mode = (int) std::round(params[MODE_PARAM].getValue());
		float fmAmt = params[FM_AMT_PARAM].getValue();
		float resAmt = params[RES_AMT_PARAM].getValue();

		for (int c = 0; c < channels; c++) {
			float pitch = inputs[VOCT_INPUT].getPolyVoltage(c) + fmAmt * inputs[FM_INPUT].getPolyVoltage(c);
			float fc = 20.f * std::pow(1000.f, freqParam) * std::pow(2.f, clamp(pitch, -10.f, 10.f));
			float res = resParam + resAmt * inputs[RES_INPUT].getPolyVoltage(c) / 10.f;
			float drive = driveParam + inputs[DRIVE_INPUT].getPolyVoltage(c) / 10.f;
			float in = inputs[IN_INPUT].getPolyVoltage(c) / 5.f;
			float out = filter[c].process(in, fc, args.sampleRate, res, drive, mode);
			outputs[OUT_OUTPUT].setVoltage(5.f * out, c);
		}
		outputs[OUT_OUTPUT].setChannels(channels);
	}
};

struct SiebWidget : ModuleWidget {
	SiebWidget(Sieb* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Sieb.svg")));
		using namespace clee;
		addParam(createParamCentered<KnobGross>(mm(L::FREQ_PARAM.x, L::FREQ_PARAM.y), module, Sieb::FREQ_PARAM));
		addParam(createParamCentered<KnobGross>(mm(L::RES_PARAM.x, L::RES_PARAM.y), module, Sieb::RES_PARAM));
		addParam(createParamCentered<clee::Knob>(mm(L::DRIVE_PARAM.x, L::DRIVE_PARAM.y), module, Sieb::DRIVE_PARAM));
		addParam(createParamCentered<KnobModus>(mm(L::MODE_PARAM.x, L::MODE_PARAM.y), module, Sieb::MODE_PARAM));
		addParam(createParamCentered<Trimmer>(mm(L::FM_AMT_PARAM.x, L::FM_AMT_PARAM.y), module, Sieb::FM_AMT_PARAM));
		addParam(createParamCentered<Trimmer>(mm(L::RES_AMT_PARAM.x, L::RES_AMT_PARAM.y), module, Sieb::RES_AMT_PARAM));
		addInput(createInputCentered<Buchse>(mm(L::IN_IN.x, L::IN_IN.y), module, Sieb::IN_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::VOCT_IN.x, L::VOCT_IN.y), module, Sieb::VOCT_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::FM_IN.x, L::FM_IN.y), module, Sieb::FM_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::RES_IN.x, L::RES_IN.y), module, Sieb::RES_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::DRIVE_IN.x, L::DRIVE_IN.y), module, Sieb::DRIVE_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::OUT_OUT.x, L::OUT_OUT.y), module, Sieb::OUT_OUTPUT));
	}
};

Model* modelSieb = createModel<Sieb, SiebWidget>("Sieb");
