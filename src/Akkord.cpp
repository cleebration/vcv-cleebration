// Akkord – macht aus einem Grundton (1 V/Okt) einen Akkord: 10 Typen, Umkehrung, 3 oder 4 Töne, enge/weite Lage.
// TONART an: Akkord passt sich der Tonart an (Dur oder harmonisch Moll) – der Grundton wählt die Stufe.
// Ausgänge: 4 einzelne Stimmen, ALLE (polyfon) und BASS (Grundton eine Oktave tiefer).
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_werk.hpp"
#include "layout/Akkord.hpp"

namespace L = layout::akkord;

struct Akkord : Module {
	enum ParamId { TYPE_PARAM, INV_PARAM, FOUR_PARAM, WIDE_PARAM, DIA_PARAM, MINOR_PARAM, KEY_PARAM, PARAMS_LEN };
	enum InputId { ROOT_INPUT, TYPE_INPUT, INV_INPUT, MINOR_INPUT, INPUTS_LEN };
	enum OutputId { ENUMS(V_OUTPUT, 4), POLY_OUTPUT, BASS_OUTPUT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	Akkord() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		std::vector<std::string> typen(clee::AKKORD_NAME, clee::AKKORD_NAME + clee::AKKORD_TYPEN);
		std::vector<std::string> noten(clee::NOTE_NAME, clee::NOTE_NAME + 12);
		configSwitch(TYPE_PARAM, 0.f, clee::AKKORD_TYPEN - 1, 1.f, "Typ (ohne TONART)", typen);
		configSwitch(INV_PARAM, 0.f, 3.f, 0.f, "Umkehrung", {"Grundstellung", "1. Umkehrung", "2. Umkehrung", "3. Umkehrung"});
		configSwitch(FOUR_PARAM, 0.f, 1.f, 0.f, "Anzahl Töne", {"3 Töne", "4 Töne"});
		configSwitch(WIDE_PARAM, 0.f, 1.f, 0.f, "Lage", {"eng", "weit"});
		configSwitch(DIA_PARAM, 0.f, 1.f, 1.f, "Tonart folgen", {"aus (Typ-Knopf)", "an (Akkord aus der Tonart)"});
		configSwitch(MINOR_PARAM, 0.f, 1.f, 1.f, "Tongeschlecht", {"Dur", "Moll (harmonisch)"});
		configSwitch(KEY_PARAM, 0.f, 11.f, 9.f, "Grundton der Tonart", noten);
		configInput(ROOT_INPUT, "Grundton (1 V/Oktave)");
		configInput(TYPE_INPUT, "Typ-CV (1 V je Typ)");
		configInput(INV_INPUT, "Umkehrung-CV (1 V je Stufe)");
		configInput(MINOR_INPUT, "Moll (Gate hoch = Moll, ersetzt den Taster)");
		for (int i = 0; i < 4; i++) configOutput(V_OUTPUT + i, "Stimme " + std::to_string(i + 1));
		configOutput(POLY_OUTPUT, "Alle Stimmen (polyfon)");
		configOutput(BASS_OUTPUT, "Bass (Grundton, eine Oktave tiefer)");
	}

	void process(const ProcessArgs& args) override {
		int grund = (int) std::round(inputs[ROOT_INPUT].getVoltage() * 12.f);
		int typ = clamp((int) std::round(params[TYPE_PARAM].getValue() + inputs[TYPE_INPUT].getVoltage()), 0, clee::AKKORD_TYPEN - 1);
		int umk = clamp((int) std::round(params[INV_PARAM].getValue() + inputs[INV_INPUT].getVoltage()), 0, 3);
		int zahl = params[FOUR_PARAM].getValue() > 0.5f ? 4 : 3;
		bool weit = params[WIDE_PARAM].getValue() > 0.5f;
		bool moll = inputs[MINOR_INPUT].isConnected() ? inputs[MINOR_INPUT].getVoltage() >= 1.f : params[MINOR_PARAM].getValue() > 0.5f;
		int tonart = (int) std::round(params[KEY_PARAM].getValue());
		clee::AkkordTone a = params[DIA_PARAM].getValue() > 0.5f ? clee::akkordDiatonisch(grund, tonart, moll, zahl, umk, weit)
		                                                     : clee::akkordTyp(grund, typ, zahl, umk, weit);
		for (int i = 0; i < 4; i++) {
			int t = i < a.n ? a.ton[i] : a.ton[a.n - 1];
			outputs[V_OUTPUT + i].setVoltage(t / 12.f);
			outputs[POLY_OUTPUT].setVoltage(t / 12.f, i);
		}
		outputs[POLY_OUTPUT].setChannels(a.n);
		outputs[BASS_OUTPUT].setVoltage(a.bass / 12.f - 1.f);
	}
};

struct AkkordWidget : ModuleWidget {
	AkkordWidget(Akkord* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Akkord.svg")));
		using namespace clee;
		addParam(createParamCentered<KnobGrossW>(mm(L::TYPE_PARAM.x, L::TYPE_PARAM.y), module, Akkord::TYPE_PARAM));
		addParam(createParamCentered<KnobGrossW>(mm(L::INV_PARAM.x, L::INV_PARAM.y), module, Akkord::INV_PARAM));
		addParam(createParamCentered<TasterW>(mm(L::FOUR_PARAM.x, L::FOUR_PARAM.y), module, Akkord::FOUR_PARAM));
		addParam(createParamCentered<TasterW>(mm(L::WIDE_PARAM.x, L::WIDE_PARAM.y), module, Akkord::WIDE_PARAM));
		addParam(createParamCentered<TasterW>(mm(L::DIA_PARAM.x, L::DIA_PARAM.y), module, Akkord::DIA_PARAM));
		addParam(createParamCentered<TasterW>(mm(L::MINOR_PARAM.x, L::MINOR_PARAM.y), module, Akkord::MINOR_PARAM));
		addParam(createParamCentered<KnobW>(mm(L::KEY_PARAM.x, L::KEY_PARAM.y), module, Akkord::KEY_PARAM));
		addInput(createInputCentered<Buchse>(mm(L::ROOT_IN.x, L::ROOT_IN.y), module, Akkord::ROOT_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::TYPE_IN.x, L::TYPE_IN.y), module, Akkord::TYPE_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::INV_IN.x, L::INV_IN.y), module, Akkord::INV_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::MINOR_IN.x, L::MINOR_IN.y), module, Akkord::MINOR_INPUT));
		const L::P vo[4] = {L::V1_OUT, L::V2_OUT, L::V3_OUT, L::V4_OUT};
		for (int i = 0; i < 4; i++) addOutput(createOutputCentered<Buchse>(mm(vo[i].x, vo[i].y), module, Akkord::V_OUTPUT + i));
		addOutput(createOutputCentered<Buchse>(mm(L::POLY_OUT.x, L::POLY_OUT.y), module, Akkord::POLY_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::BASS_OUT.x, L::BASS_OUT.y), module, Akkord::BASS_OUTPUT));
	}
};

Model* modelAkkord = createModel<Akkord, AkkordWidget>("Akkord");
