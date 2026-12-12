// Zufall – Melodie-Generator: eine Schleife von LÄNGE Tönen in SKALA/GRUNDTON. HALTEN 100 % = Schleife bleibt,
// 0 % = jeder Ton neu. SPRUNG = Intervallgröße, UMFANG = Oktaven, DICHTE = Anteil gespielter Töne.
// NEU würfelt die ganze Schleife neu. TONART-Eingang verschiebt den Grundton (1 V/Okt, auf Halbtöne gerundet).
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_werk.hpp"
#include "layout/Zufall.hpp"

namespace L = layout::zufall;

struct Zufall : Module {
	enum ParamId { LOCK_PARAM, JUMP_PARAM, DENSITY_PARAM, LENGTH_PARAM, RANGE_PARAM, SCALE_PARAM, ROOT_PARAM, NEW_PARAM, PARAMS_LEN };
	enum InputId { CLOCK_INPUT, RESET_INPUT, NEW_INPUT, KEY_INPUT, LOCK_INPUT, DENSITY_INPUT, INPUTS_LEN };
	enum OutputId { CV_OUTPUT, GATE_OUTPUT, TRIG_OUTPUT, OUTPUTS_LEN };
	enum LightId { GATE_LIGHT, LIGHTS_LEN };

	clee::ZufallCore core;
	clee::Schmitt clockTrig, resetTrig, newTrig, newButton;
	dsp::PulseGenerator trigPulse;
	float sinceReset = 1.f;
	bool gateOn = false;

	Zufall() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(LOCK_PARAM, 0.f, 1.f, 0.8f, "Halten (100 % = Schleife bleibt)", " %", 0.f, 100.f);
		configParam(JUMP_PARAM, 0.f, 1.f, 0.3f, "Sprung (Intervallgröße)", " %", 0.f, 100.f);
		configParam(DENSITY_PARAM, 0.f, 1.f, 0.8f, "Dichte (Anteil gespielter Töne)", " %", 0.f, 100.f);
		std::vector<std::string> laengen;
		for (int i = 1; i <= clee::ZufallCore::MAX; i++) laengen.push_back(std::to_string(i));
		configSwitch(LENGTH_PARAM, 1.f, clee::ZufallCore::MAX, 8.f, "Länge der Schleife", laengen);
		configSwitch(RANGE_PARAM, 1.f, 4.f, 2.f, "Umfang", {"1 Oktave", "2 Oktaven", "3 Oktaven", "4 Oktaven"});
		std::vector<std::string> skalen(clee::SKALA_NAME, clee::SKALA_NAME + clee::SKALA_COUNT);
		std::vector<std::string> noten(clee::NOTE_NAME, clee::NOTE_NAME + 12);
		configSwitch(SCALE_PARAM, 0.f, clee::SKALA_COUNT - 1, 3.f, "Skala", skalen);
		configSwitch(ROOT_PARAM, 0.f, 11.f, 9.f, "Grundton", noten);
		configButton(NEW_PARAM, "Neu würfeln");
		configInput(CLOCK_INPUT, "Takt");
		configInput(RESET_INPUT, "Reset (nächster Takt = erster Ton)");
		configInput(NEW_INPUT, "Neu würfeln (Trigger)");
		configInput(KEY_INPUT, "Tonart verschieben (1 V/Oktave)");
		configInput(LOCK_INPUT, "Halten-CV (10 V = voll)");
		configInput(DENSITY_INPUT, "Dichte-CV (10 V = voll)");
		configOutput(CV_OUTPUT, "Tonhöhe (1 V/Oktave)");
		configOutput(GATE_OUTPUT, "Gate (folgt dem Takt)");
		configOutput(TRIG_OUTPUT, "Trigger je gespieltem Ton");
		configLight(GATE_LIGHT, "Ton");
	}

	void onReset() override { core = clee::ZufallCore(); }

	json_t* dataToJson() override {
		// Schleife speichern, damit eine gefundene Melodie beim Laden bleibt
		json_t* root = json_object();
		json_t* d = json_array();
		json_t* w = json_array();
		for (int i = 0; i < clee::ZufallCore::MAX; i++) {
			json_array_append_new(d, json_integer(core.deg[i]));
			json_array_append_new(w, json_real(core.wurf[i]));
		}
		json_object_set_new(root, "stufen", d);
		json_object_set_new(root, "wuerfe", w);
		json_object_set_new(root, "zufall", json_integer(core.rng.s));
		return root;
	}
	void dataFromJson(json_t* root) override {
		json_t* d = json_object_get(root, "stufen");
		json_t* w = json_object_get(root, "wuerfe");
		json_t* z = json_object_get(root, "zufall");
		for (int i = 0; i < clee::ZufallCore::MAX; i++) {
			if (d && json_array_get(d, i)) core.deg[i] = json_integer_value(json_array_get(d, i));
			if (w && json_array_get(w, i)) core.wurf[i] = json_number_value(json_array_get(w, i));
		}
		if (z && json_integer_value(z)) core.rng.s = (uint32_t) json_integer_value(z);
	}

	void process(const ProcessArgs& args) override {
		int skala = (int) std::round(params[SCALE_PARAM].getValue());
		int l[12];
		int stufenJeOktave = clee::skalaListe(skala, l);
		int oktaven = (int) std::round(params[RANGE_PARAM].getValue());
		float sprung = params[JUMP_PARAM].getValue();
		float halten = clamp(params[LOCK_PARAM].getValue() + inputs[LOCK_INPUT].getVoltage() / 10.f, 0.f, 1.f);
		float dichte = clamp(params[DENSITY_PARAM].getValue() + inputs[DENSITY_INPUT].getVoltage() / 10.f, 0.f, 1.f);
		int len = (int) std::round(params[LENGTH_PARAM].getValue());

		if (newTrig.process(inputs[NEW_INPUT].getVoltage()) | newButton.process(params[NEW_PARAM].getValue() * 10.f))
			core.neu(stufenJeOktave, oktaven, sprung);
		sinceReset += args.sampleTime;
		if (resetTrig.process(inputs[RESET_INPUT].getVoltage())) {
			core.reset();
			sinceReset = 0.f;
		}
		float clk = inputs[CLOCK_INPUT].getVoltage();
		if (clockTrig.process(clk) && (sinceReset == 0.f || sinceReset > 1e-3f)) {
			core.clock(len, halten, stufenJeOktave, oktaven, sprung);
			gateOn = core.wurf[core.step] < dichte;
			if (gateOn) trigPulse.trigger(1e-3f);
		}
		int grund = (int) std::round(params[ROOT_PARAM].getValue()) + (int) std::round(inputs[KEY_INPUT].getVoltage() * 12.f);
		int grundPc = ((grund % 12) + 12) % 12;
		int grundOkt = (grund - grundPc) / 12;
		int stufe = std::min(core.deg[core.step], stufenJeOktave * oktaven);
		outputs[CV_OUTPUT].setVoltage(clee::stufeVolt(stufe, skala, grundPc) + grundOkt);
		bool g = gateOn && !core.armed && clk >= 1.f;
		outputs[GATE_OUTPUT].setVoltage(g ? 10.f : 0.f);
		outputs[TRIG_OUTPUT].setVoltage(trigPulse.process(args.sampleTime) ? 10.f : 0.f);
		lights[GATE_LIGHT].setBrightnessSmooth(g ? 1.f : 0.f, args.sampleTime * 4.f);
	}
};

struct ZufallWidget : ModuleWidget {
	ZufallWidget(Zufall* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Zufall.svg")));
		using namespace clee;
		addParam(createParamCentered<KnobGrossW>(mm(L::LOCK_PARAM.x, L::LOCK_PARAM.y), module, Zufall::LOCK_PARAM));
		addParam(createParamCentered<KnobGrossW>(mm(L::JUMP_PARAM.x, L::JUMP_PARAM.y), module, Zufall::JUMP_PARAM));
		addParam(createParamCentered<KnobGrossW>(mm(L::DENSITY_PARAM.x, L::DENSITY_PARAM.y), module, Zufall::DENSITY_PARAM));
		addParam(createParamCentered<KnobW>(mm(L::LENGTH_PARAM.x, L::LENGTH_PARAM.y), module, Zufall::LENGTH_PARAM));
		addParam(createParamCentered<KnobW>(mm(L::RANGE_PARAM.x, L::RANGE_PARAM.y), module, Zufall::RANGE_PARAM));
		addParam(createParamCentered<KnobW>(mm(L::SCALE_PARAM.x, L::SCALE_PARAM.y), module, Zufall::SCALE_PARAM));
		addParam(createParamCentered<KnobW>(mm(L::ROOT_PARAM.x, L::ROOT_PARAM.y), module, Zufall::ROOT_PARAM));
		addParam(createParamCentered<TasterKurzW>(mm(L::NEW_PARAM.x, L::NEW_PARAM.y), module, Zufall::NEW_PARAM));
		addChild(createLightCentered<LeuchteW>(mm(L::GATE_LIGHT.x, L::GATE_LIGHT.y), module, Zufall::GATE_LIGHT));
		addInput(createInputCentered<Buchse>(mm(L::CLOCK_IN.x, L::CLOCK_IN.y), module, Zufall::CLOCK_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::RESET_IN.x, L::RESET_IN.y), module, Zufall::RESET_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::NEW_IN.x, L::NEW_IN.y), module, Zufall::NEW_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::KEY_IN.x, L::KEY_IN.y), module, Zufall::KEY_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::LOCK_IN.x, L::LOCK_IN.y), module, Zufall::LOCK_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::DENSITY_IN.x, L::DENSITY_IN.y), module, Zufall::DENSITY_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::CV_OUT.x, L::CV_OUT.y), module, Zufall::CV_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::GATE_OUT.x, L::GATE_OUT.y), module, Zufall::GATE_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::TRIG_OUT.x, L::TRIG_OUT.y), module, Zufall::TRIG_OUTPUT));
	}
};

Model* modelZufall = createModel<Zufall, ZufallWidget>("Zufall");
