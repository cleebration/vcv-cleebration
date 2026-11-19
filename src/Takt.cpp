// Takt – Taktgeber 30–300 BPM mit Swing, 4 Ausgängen mit Teiler/Vielfach (÷16 … ×16), externem Takt,
// START/RESET (Taster + Eingänge) und BPM-Ausgang nach VCV-Norm (0 V = 120 BPM, 1 V/Verdopplung).
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_zeit.hpp"
#include "layout/Takt.hpp"

namespace L = layout::takt;

struct Takt : Module {
	static const int N = 4;
	enum ParamId { BPM_PARAM, SWING_PARAM, RUN_PARAM, RESET_PARAM, ENUMS(RATIO_PARAM, N), PARAMS_LEN };
	enum InputId { EXT_INPUT, RESET_INPUT, RUN_INPUT, BPM_INPUT, INPUTS_LEN };
	enum OutputId { ENUMS(RATIO_OUTPUT, N), CLOCK_OUTPUT, BPM_OUTPUT, RESET_OUTPUT, RUN_OUTPUT, OUTPUTS_LEN };
	enum LightId { BEAT_LIGHT, RUN_LIGHT, RESET_LIGHT, LIGHTS_LEN };

	clee::TaktCore core;
	clee::Schmitt extTrig, resetTrig, runTrig, resetButton;
	dsp::PulseGenerator resetPulse;
	bool wasRunning = false;
	bool lastExt = false;

	Takt() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(BPM_PARAM, 30.f, 300.f, 120.f, "Tempo", " BPM");
		configParam(SWING_PARAM, 0.f, 1.f, 0.f, "Swing (zweiter Impuls später)", " %", 0.f, 25.f, 50.f);
		configSwitch(RUN_PARAM, 0.f, 1.f, 1.f, "Start/Stopp", {"steht", "läuft"});
		configButton(RESET_PARAM, "Reset (zurück auf Schlag 1)");
		const float defaults[N] = {(float) clee::RATIO_X1, 7.f, 3.f, 0.f};  // ×1, ×2, ÷4, ÷16
		std::vector<std::string> labels(clee::RATIO_LABEL, clee::RATIO_LABEL + clee::RATIO_COUNT);
		for (int i = 0; i < N; i++) {
			configSwitch(RATIO_PARAM + i, 0.f, clee::RATIO_COUNT - 1, defaults[i], "Ausgang " + std::to_string(i + 1), labels);
			configOutput(RATIO_OUTPUT + i, "Takt " + std::to_string(i + 1));
		}
		configInput(EXT_INPUT, "Externer Takt (1 Impuls je Viertel; ersetzt TEMPO)");
		configInput(RESET_INPUT, "Reset");
		configInput(RUN_INPUT, "Start/Stopp umschalten (Trigger)");
		configInput(BPM_INPUT, "Tempo-CV (1 V = doppelt so schnell)");
		configOutput(CLOCK_OUTPUT, "Takt (Viertel)");
		configOutput(BPM_OUTPUT, "Tempo (0 V = 120 BPM, 1 V/Verdopplung)");
		configOutput(RESET_OUTPUT, "Reset (Trigger)");
		configOutput(RUN_OUTPUT, "Läuft (Gate)");
		configLight(BEAT_LIGHT, "Schlag");
	}

	void onReset() override {
		core = clee::TaktCore();
		wasRunning = false;
	}

	void doReset() {
		core.reset();
		resetPulse.trigger(1e-3f);
	}

	void process(const ProcessArgs& args) override {
		// START/STOPP über Eingang schaltet den Taster um
		if (runTrig.process(inputs[RUN_INPUT].getVoltage()))
			params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);
		bool running = params[RUN_PARAM].getValue() > 0.5f;
		// Jeder Start beginnt bei Schlag 1
		if (running && !wasRunning) doReset();
		wasRunning = running;

		bool resetNow = resetTrig.process(inputs[RESET_INPUT].getVoltage());
		resetNow |= resetButton.process(params[RESET_PARAM].getValue() * 10.f);
		if (resetNow) doReset();

		bool ext = inputs[EXT_INPUT].isConnected();
		if (ext != lastExt) {
			core.reset();
			core.extPeriod = 0.f;
			lastExt = ext;
		}
		bool extEdge = extTrig.process(inputs[EXT_INPUT].getVoltage());

		float bpm = params[BPM_PARAM].getValue() * std::pow(2.f, clamp(inputs[BPM_INPUT].getVoltage(), -4.f, 4.f));
		bpm = clamp(bpm, 1.f, 1000.f);

		if (running) {
			if (ext) core.advanceExt(args.sampleTime, extEdge);
			else core.advance(args.sampleTime, bpm);
		}

		float swing = params[SWING_PARAM].getValue();
		for (int i = 0; i < N; i++) {
			int r = clamp((int) std::round(params[RATIO_PARAM + i].getValue()), 0, clee::RATIO_COUNT - 1);
			bool g = running && core.gate(clee::RATIO_MUL[r], clee::RATIO_DIV[r], swing);
			outputs[RATIO_OUTPUT + i].setVoltage(g ? 10.f : 0.f);
		}
		bool beat = running && core.gate(1, 1, 0.f);
		outputs[CLOCK_OUTPUT].setVoltage(running && core.gate(1, 1, swing) ? 10.f : 0.f);

		float bpmNow = ext ? core.extBpm() : bpm;
		outputs[BPM_OUTPUT].setVoltage(bpmNow > 0.f ? std::log2(bpmNow / 120.f) : 0.f);
		bool rp = resetPulse.process(args.sampleTime);
		outputs[RESET_OUTPUT].setVoltage(rp ? 10.f : 0.f);
		outputs[RUN_OUTPUT].setVoltage(running ? 10.f : 0.f);

		lights[BEAT_LIGHT].setBrightnessSmooth(beat ? 1.f : 0.f, args.sampleTime * 4.f);
		lights[RUN_LIGHT].setBrightness(running ? 1.f : 0.f);
		lights[RESET_LIGHT].setBrightnessSmooth(rp ? 1.f : 0.f, args.sampleTime * 0.1f);
	}
};

struct TaktWidget : ModuleWidget {
	TaktWidget(Takt* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Takt.svg")));
		using namespace clee;
		addParam(createParamCentered<KnobGrossZ>(mm(L::BPM_PARAM.x, L::BPM_PARAM.y), module, Takt::BPM_PARAM));
		addParam(createParamCentered<KnobZ>(mm(L::SWING_PARAM.x, L::SWING_PARAM.y), module, Takt::SWING_PARAM));
		addParam(createParamCentered<TasterZ>(mm(L::RUN_PARAM.x, L::RUN_PARAM.y), module, Takt::RUN_PARAM));
		addParam(createParamCentered<TasterKurzZ>(mm(L::RESET_PARAM.x, L::RESET_PARAM.y), module, Takt::RESET_PARAM));
		addChild(createLightCentered<LeuchteZ>(mm(L::BEAT_LIGHT.x, L::BEAT_LIGHT.y), module, Takt::BEAT_LIGHT));
		addChild(createLightCentered<LeuchteZ>(mm(L::RUN_LIGHT.x, L::RUN_LIGHT.y), module, Takt::RUN_LIGHT));
		addChild(createLightCentered<LeuchteZ>(mm(L::RESET_LIGHT.x, L::RESET_LIGHT.y), module, Takt::RESET_LIGHT));
		const layout::takt::P ratioP[4] = {L::RATIO1_PARAM, L::RATIO2_PARAM, L::RATIO3_PARAM, L::RATIO4_PARAM};
		const layout::takt::P ratioO[4] = {L::RATIO1_OUT, L::RATIO2_OUT, L::RATIO3_OUT, L::RATIO4_OUT};
		for (int i = 0; i < Takt::N; i++) {
			addParam(createParamCentered<KnobZ>(mm(ratioP[i].x, ratioP[i].y), module, Takt::RATIO_PARAM + i));
			addOutput(createOutputCentered<Buchse>(mm(ratioO[i].x, ratioO[i].y), module, Takt::RATIO_OUTPUT + i));
		}
		addInput(createInputCentered<Buchse>(mm(L::EXT_IN.x, L::EXT_IN.y), module, Takt::EXT_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::RESET_IN.x, L::RESET_IN.y), module, Takt::RESET_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::RUN_IN.x, L::RUN_IN.y), module, Takt::RUN_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::BPM_IN.x, L::BPM_IN.y), module, Takt::BPM_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::CLOCK_OUT.x, L::CLOCK_OUT.y), module, Takt::CLOCK_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::BPM_OUT.x, L::BPM_OUT.y), module, Takt::BPM_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::RESET_OUT.x, L::RESET_OUT.y), module, Takt::RESET_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::RUN_OUT.x, L::RUN_OUT.y), module, Takt::RUN_OUTPUT));
	}
};

Model* modelTakt = createModel<Takt, TaktWidget>("Takt");
