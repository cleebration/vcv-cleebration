// Leiter – Quantisierer: rundet 1 V/Okt auf die nächste erlaubte Note. 12 Tasten (C … H) wählen die Noten;
// SKALA und GRUNDTON setzen die Tasten neu, sobald man sie dreht. TRIG angeschlossen = nur bei Trigger übernehmen.
// WECHSEL gibt einen Trigger, wenn sich die Ausgangsnote ändert. Polyfon.
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_zeit.hpp"
#include "layout/Leiter.hpp"

namespace L = layout::leiter;

struct Leiter : Module {
	enum ParamId { ENUMS(NOTE_PARAM, 12), SCALE_PARAM, ROOT_PARAM, PARAMS_LEN };
	enum InputId { IN_INPUT, TRIG_INPUT, INPUTS_LEN };
	enum OutputId { OUT_OUTPUT, CHANGE_OUTPUT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	clee::Schmitt trig[PORT_MAX_CHANNELS];
	dsp::PulseGenerator change[PORT_MAX_CHANNELS];
	float held[PORT_MAX_CHANNELS] = {};
	float last[PORT_MAX_CHANNELS] = {};
	int lastScale = -1, lastRoot = -1;
	dsp::ClockDivider knobCheck;

	Leiter() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		std::vector<std::string> skalen(clee::SKALA_NAME, clee::SKALA_NAME + clee::SKALA_COUNT);
		std::vector<std::string> noten(clee::NOTE_NAME, clee::NOTE_NAME + 12);
		uint16_t start = clee::skalaAuf(1, 0);  // C-Dur
		for (int n = 0; n < 12; n++)
			configSwitch(NOTE_PARAM + n, 0.f, 1.f, (start >> n) & 1 ? 1.f : 0.f, std::string("Note ") + clee::NOTE_NAME[n], {"aus", "an"});
		configSwitch(SCALE_PARAM, 0.f, clee::SKALA_COUNT - 1, 1.f, "Skala (setzt die Tasten)", skalen);
		configSwitch(ROOT_PARAM, 0.f, 11.f, 0.f, "Grundton (setzt die Tasten)", noten);
		configInput(IN_INPUT, "Tonhöhe (1 V/Oktave)");
		configInput(TRIG_INPUT, "Trigger (angeschlossen: nur bei Trigger übernehmen)");
		configOutput(OUT_OUTPUT, "Tonhöhe quantisiert (1 V/Oktave)");
		configOutput(CHANGE_OUTPUT, "Notenwechsel (Trigger)");
		configBypass(IN_INPUT, OUT_OUTPUT);
		knobCheck.setDivision(64);
	}

	void onReset() override {
		lastScale = lastRoot = -1;  // Tasten aus SKALA/GRUNDTON neu setzen
	}

	json_t* dataToJson() override {
		// Merkt sich die zuletzt geladene Skala, damit eigene Tasten-Änderungen beim Laden bleiben
		json_t* root = json_object();
		json_object_set_new(root, "lastScale", json_integer(lastScale));
		json_object_set_new(root, "lastRoot", json_integer(lastRoot));
		return root;
	}
	void dataFromJson(json_t* root) override {
		json_t* s = json_object_get(root, "lastScale");
		json_t* r = json_object_get(root, "lastRoot");
		if (s) lastScale = json_integer_value(s);
		if (r) lastRoot = json_integer_value(r);
	}

	uint16_t mask() {
		uint16_t m = 0;
		for (int n = 0; n < 12; n++)
			if (params[NOTE_PARAM + n].getValue() > 0.5f) m |= 1 << n;
		return m;
	}

	void process(const ProcessArgs& args) override {
		if (knobCheck.process()) {
			int sc = (int) std::round(params[SCALE_PARAM].getValue());
			int rt = (int) std::round(params[ROOT_PARAM].getValue());
			if (sc != lastScale || rt != lastRoot) {
				// erster Lauf nach dem Laden eines alten Patches: Tasten nicht überschreiben
				if (lastScale >= 0 || lastRoot >= 0 || mask() == 0) {
					uint16_t m = clee::skalaAuf(sc, rt);
					for (int n = 0; n < 12; n++) params[NOTE_PARAM + n].setValue((m >> n) & 1 ? 1.f : 0.f);
				}
				lastScale = sc;
				lastRoot = rt;
			}
		}

		uint16_t m = mask();
		int channels = std::max(1, inputs[IN_INPUT].getChannels());
		bool sh = inputs[TRIG_INPUT].isConnected();
		for (int c = 0; c < channels; c++) {
			float in = inputs[IN_INPUT].getVoltage(c);
			if (!sh || trig[c].process(inputs[TRIG_INPUT].getPolyVoltage(c))) held[c] = in;
			float q = clee::quantize(held[c], m);
			if (q != last[c]) {
				change[c].trigger(1e-3f);
				last[c] = q;
			}
			outputs[OUT_OUTPUT].setVoltage(q, c);
			outputs[CHANGE_OUTPUT].setVoltage(change[c].process(args.sampleTime) ? 10.f : 0.f, c);
		}
		outputs[OUT_OUTPUT].setChannels(channels);
		outputs[CHANGE_OUTPUT].setChannels(channels);
	}
};

struct LeiterWidget : ModuleWidget {
	LeiterWidget(Leiter* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Leiter.svg")));
		using namespace clee;
		const L::P noteP[12] = {L::NOTE0_PARAM, L::NOTE1_PARAM, L::NOTE2_PARAM, L::NOTE3_PARAM,
		                        L::NOTE4_PARAM, L::NOTE5_PARAM, L::NOTE6_PARAM, L::NOTE7_PARAM,
		                        L::NOTE8_PARAM, L::NOTE9_PARAM, L::NOTE10_PARAM, L::NOTE11_PARAM};
		for (int n = 0; n < 12; n++)
			addParam(createParamCentered<TasterZ>(mm(noteP[n].x, noteP[n].y), module, Leiter::NOTE_PARAM + n));
		addParam(createParamCentered<KnobGrossZ>(mm(L::SCALE_PARAM.x, L::SCALE_PARAM.y), module, Leiter::SCALE_PARAM));
		addParam(createParamCentered<KnobZ>(mm(L::ROOT_PARAM.x, L::ROOT_PARAM.y), module, Leiter::ROOT_PARAM));
		addInput(createInputCentered<Buchse>(mm(L::IN_IN.x, L::IN_IN.y), module, Leiter::IN_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::TRIG_IN.x, L::TRIG_IN.y), module, Leiter::TRIG_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::OUT_OUT.x, L::OUT_OUT.y), module, Leiter::OUT_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::CHANGE_OUT.x, L::CHANGE_OUT.y), module, Leiter::CHANGE_OUTPUT));
	}
};

Model* modelLeiter = createModel<Leiter, LeiterWidget>("Leiter");
