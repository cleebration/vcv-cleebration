// Dirigent – ein Trigger, ein ganzes Stück: START zählt den Takt (16tel) nach FORM (z. B. A A B A) mit TAKTE je Teil
// und DURCHLÄUFE, gibt Akkord-Grundtöne nach ABFOLGE (Tango, Milonga, Vals, Pop, Blues) in der TONART aus,
// eine Intensität (A ruhig → C am meisten, letzter Takt klingt aus) und ENDE am Schluss. Der TAKT-Ausgang
// gibt den Takt nur weiter, solange das Stück läuft – so starten und stoppen alle angeschlossenen Module mit.
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_werk.hpp"
#include "layout/Dirigent.hpp"

namespace L = layout::dirigent;

struct Dirigent : Module {
	enum ParamId { START_PARAM, STOP_PARAM, FORM_PARAM, PROG_PARAM, KEY_PARAM, BARS_PARAM, PASSES_PARAM, WALTZ_PARAM, PARAMS_LEN };
	enum InputId { CLOCK_INPUT, START_INPUT, STOP_INPUT, INPUTS_LEN };
	enum OutputId { CLOCK_OUTPUT, RUN_OUTPUT, RESET_OUTPUT, EOC_OUTPUT, PART_OUTPUT, ROOT_OUTPUT, MINOR_OUTPUT, BAR_OUTPUT,
		            PARTCV_OUTPUT, INTENS_OUTPUT, OUTPUTS_LEN };
	enum LightId { RUN_LIGHT, PARTA_LIGHT, PARTB_LIGHT, PARTC_LIGHT, LIGHTS_LEN };

	clee::DirigentCore core;
	clee::Schmitt clockTrig, startTrig, stopTrig, startButton, stopButton;
	dsp::PulseGenerator resetPulse, eocPulse, barPulse, partPulse;
	bool pulseCounted = false;

	Dirigent() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configButton(START_PARAM, "Start (Stück von vorn)");
		configButton(STOP_PARAM, "Stopp");
		std::vector<std::string> formen(clee::FORM_NAME, clee::FORM_NAME + clee::FORM_ZAHL);
		std::vector<std::string> abfolgen;
		for (int i = 0; i < clee::PROG_ZAHL; i++) abfolgen.push_back(clee::progression(i).name);
		std::vector<std::string> noten(clee::NOTE_NAME, clee::NOTE_NAME + 12);
		configSwitch(FORM_PARAM, 0.f, clee::FORM_ZAHL - 1, 0.f, "Form", formen);
		configSwitch(PROG_PARAM, 0.f, clee::PROG_ZAHL - 1, 0.f, "Akkord-Abfolge", abfolgen);
		configSwitch(KEY_PARAM, 0.f, 11.f, 9.f, "Tonart (Grundton)", noten);
		configSwitch(BARS_PARAM, 0.f, 2.f, 1.f, "Takte je Teil", {"2", "4", "8"});
		configSwitch(PASSES_PARAM, 0.f, 4.f, 1.f, "Durchläufe der Form", {"1", "2", "3", "4", "endlos"});
		configSwitch(WALTZ_PARAM, 0.f, 1.f, 0.f, "Taktart", {"4/4 (16 Schritte)", "3/4 (12 Schritte)"});
		configInput(CLOCK_INPUT, "Takt (16tel)");
		configInput(START_INPUT, "Start (Trigger)");
		configInput(STOP_INPUT, "Stopp (Trigger)");
		configOutput(CLOCK_OUTPUT, "Takt – nur solange das Stück läuft");
		configOutput(RUN_OUTPUT, "Läuft (Gate)");
		configOutput(RESET_OUTPUT, "Reset beim Start (Trigger)");
		configOutput(EOC_OUTPUT, "Ende des Stücks (Trigger)");
		configOutput(PART_OUTPUT, "Neuer Teil (Trigger)");
		configOutput(ROOT_OUTPUT, "Akkord-Grundton (1 V/Oktave)");
		configOutput(MINOR_OUTPUT, "Moll (Gate)");
		configOutput(BAR_OUTPUT, "Taktstrich (Trigger je Takt)");
		configOutput(PARTCV_OUTPUT, "Teil als Spannung (A = 0 V, B = 1 V, C = 2 V)");
		configOutput(INTENS_OUTPUT, "Intensität (0–10 V)");
		configLight(RUN_LIGHT, "Läuft");
		configLight(PARTA_LIGHT, "Teil A");
		configLight(PARTB_LIGHT, "Teil B");
		configLight(PARTC_LIGHT, "Teil C");
	}

	void onReset() override {
		core = clee::DirigentCore();
		pulseCounted = false;
	}

	void process(const ProcessArgs& args) override {
		int form = (int) std::round(params[FORM_PARAM].getValue());
		int prog = (int) std::round(params[PROG_PARAM].getValue());
		int tonart = (int) std::round(params[KEY_PARAM].getValue());
		int takte = clee::TAKTE_WAHL[clamp((int) std::round(params[BARS_PARAM].getValue()), 0, 2)];
		int durch = clee::DURCHLAUF_WAHL[clamp((int) std::round(params[PASSES_PARAM].getValue()), 0, 4)];
		int steps = params[WALTZ_PARAM].getValue() > 0.5f ? 12 : 16;

		if (startTrig.process(inputs[START_INPUT].getVoltage()) | startButton.process(params[START_PARAM].getValue() * 10.f)) {
			core.start();
			resetPulse.trigger(1e-3f);
		}
		if (stopTrig.process(inputs[STOP_INPUT].getVoltage()) | stopButton.process(params[STOP_PARAM].getValue() * 10.f))
			core.stopp();

		float clk = inputs[CLOCK_INPUT].getVoltage();
		bool clockHigh = clk >= 1.f;
		if (clockTrig.process(clk)) {
			bool gezaehlt = core.clock(form, takte, durch, steps);
			pulseCounted = gezaehlt;
			if (core.evTakt) barPulse.trigger(1e-3f);
			if (core.evTeil) partPulse.trigger(1e-3f);
			if (core.evEnde) eocPulse.trigger(1e-3f);
		}
		if (!clockHigh) pulseCounted = false;

		// Takt nur weitergeben, wenn der Dirigent diese Flanke selbst gezählt hat (kein halber Impuls beim Start)
		outputs[CLOCK_OUTPUT].setVoltage(core.running && pulseCounted && clockHigh ? 10.f : 0.f);
		outputs[RUN_OUTPUT].setVoltage(core.running ? 10.f : 0.f);
		outputs[RESET_OUTPUT].setVoltage(resetPulse.process(args.sampleTime) ? 10.f : 0.f);
		outputs[EOC_OUTPUT].setVoltage(eocPulse.process(args.sampleTime) ? 10.f : 0.f);
		outputs[PART_OUTPUT].setVoltage(partPulse.process(args.sampleTime) ? 10.f : 0.f);
		outputs[BAR_OUTPUT].setVoltage(barPulse.process(args.sampleTime) ? 10.f : 0.f);
		const clee::Progression& p = clee::progression(prog);
		int akk = core.akkord(form, prog, takte, durch, steps);
		outputs[ROOT_OUTPUT].setVoltage((tonart + akk) / 12.f);
		outputs[MINOR_OUTPUT].setVoltage(p.moll ? 10.f : 0.f);
		int teil = core.teilBuchstabe(form);
		outputs[PARTCV_OUTPUT].setVoltage((float) teil);
		outputs[INTENS_OUTPUT].setVoltage(10.f * core.intensitaet(form, takte, durch, steps));

		lights[RUN_LIGHT].setBrightness(core.running ? 1.f : 0.f);
		for (int i = 0; i < 3; i++) lights[PARTA_LIGHT + i].setBrightness(core.running && teil == i ? 1.f : 0.f);
	}
};

struct DirigentWidget : ModuleWidget {
	DirigentWidget(Dirigent* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Dirigent.svg")));
		using namespace clee;
		addParam(createParamCentered<TasterKurzW>(mm(L::START_PARAM.x, L::START_PARAM.y), module, Dirigent::START_PARAM));
		addParam(createParamCentered<TasterKurzW>(mm(L::STOP_PARAM.x, L::STOP_PARAM.y), module, Dirigent::STOP_PARAM));
		addChild(createLightCentered<LeuchteW>(mm(L::RUN_LIGHT.x, L::RUN_LIGHT.y), module, Dirigent::RUN_LIGHT));
		addChild(createLightCentered<LeuchteW>(mm(L::PARTA_LIGHT.x, L::PARTA_LIGHT.y), module, Dirigent::PARTA_LIGHT));
		addChild(createLightCentered<LeuchteW>(mm(L::PARTB_LIGHT.x, L::PARTB_LIGHT.y), module, Dirigent::PARTB_LIGHT));
		addChild(createLightCentered<LeuchteW>(mm(L::PARTC_LIGHT.x, L::PARTC_LIGHT.y), module, Dirigent::PARTC_LIGHT));
		addParam(createParamCentered<KnobGrossW>(mm(L::FORM_PARAM.x, L::FORM_PARAM.y), module, Dirigent::FORM_PARAM));
		addParam(createParamCentered<KnobGrossW>(mm(L::PROG_PARAM.x, L::PROG_PARAM.y), module, Dirigent::PROG_PARAM));
		addParam(createParamCentered<KnobW>(mm(L::KEY_PARAM.x, L::KEY_PARAM.y), module, Dirigent::KEY_PARAM));
		addParam(createParamCentered<KnobW>(mm(L::BARS_PARAM.x, L::BARS_PARAM.y), module, Dirigent::BARS_PARAM));
		addParam(createParamCentered<KnobW>(mm(L::PASSES_PARAM.x, L::PASSES_PARAM.y), module, Dirigent::PASSES_PARAM));
		addParam(createParamCentered<TasterW>(mm(L::WALTZ_PARAM.x, L::WALTZ_PARAM.y), module, Dirigent::WALTZ_PARAM));
		addInput(createInputCentered<Buchse>(mm(L::CLOCK_IN.x, L::CLOCK_IN.y), module, Dirigent::CLOCK_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::START_IN.x, L::START_IN.y), module, Dirigent::START_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::STOP_IN.x, L::STOP_IN.y), module, Dirigent::STOP_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::CLOCK_OUT.x, L::CLOCK_OUT.y), module, Dirigent::CLOCK_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::RUN_OUT.x, L::RUN_OUT.y), module, Dirigent::RUN_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::RESET_OUT.x, L::RESET_OUT.y), module, Dirigent::RESET_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::EOC_OUT.x, L::EOC_OUT.y), module, Dirigent::EOC_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::PART_OUT.x, L::PART_OUT.y), module, Dirigent::PART_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::ROOT_OUT.x, L::ROOT_OUT.y), module, Dirigent::ROOT_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::MINOR_OUT.x, L::MINOR_OUT.y), module, Dirigent::MINOR_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::BAR_OUT.x, L::BAR_OUT.y), module, Dirigent::BAR_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::PARTCV_OUT.x, L::PARTCV_OUT.y), module, Dirigent::PARTCV_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::INTENS_OUT.x, L::INTENS_OUT.y), module, Dirigent::INTENS_OUTPUT));
	}
};

Model* modelDirigent = createModel<Dirigent, DirigentWidget>("Dirigent");
