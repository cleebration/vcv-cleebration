// Echo – Stereo-Echo 1 ms – 2 s mit WIEDERHOLUNGEN, FARBE (dunkel → hell), MISCHUNG und PING-PONG.
// TAKT angeschlossen (1 Impuls je Viertel): ZEIT wählt einen Notenwert (1/16 … 1/1). Zeitänderungen gleiten wie ein Band.
#include "plugin.hpp"
#include "components.hpp"
#include "dsp/clee_klang.hpp"
#include "layout/Echo.hpp"

namespace L = layout::echo;

static const int NOTEN_ZAHL = 10;
static const char* const NOTEN_NAME[NOTEN_ZAHL] = {"1/16", "1/8 Triole", "1/8", "1/4 Triole", "1/8 punktiert",
                                                     "1/4", "1/2 Triole", "1/4 punktiert", "1/2", "1/1"};
static const float NOTEN_VIERTEL[NOTEN_ZAHL] = {0.25f, 1.f / 3.f, 0.5f, 2.f / 3.f, 0.75f, 1.f, 4.f / 3.f, 1.5f, 2.f, 4.f};

struct Echo : Module {
	enum ParamId { TIME_PARAM, FB_PARAM, COLOR_PARAM, MIX_PARAM, PING_PARAM, PARAMS_LEN };
	enum InputId { L_INPUT, R_INPUT, CLOCK_INPUT, TIME_INPUT, INPUTS_LEN };
	enum OutputId { L_OUTPUT, R_OUTPUT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	clee::EchoKern kern;
	clee::Schmitt clockTrig;
	clee::TaktFolger folger;
	float sr = 0.f;

	static int note(float v) { return clamp((int) std::round(v * (NOTEN_ZAHL - 1)), 0, NOTEN_ZAHL - 1); }
	static float sekunden(float v) { return 0.001f * std::pow(2000.f, v); }

	Echo();

	void process(const ProcessArgs& args) override {
		if (sr != args.sampleRate) {
			kern.init(args.sampleRate, 4.2f);
			sr = args.sampleRate;
		}
		float v = params[TIME_PARAM].getValue();
		float sek = sekunden(v);
		if (inputs[CLOCK_INPUT].isConnected()) {
			folger.process(args.sampleTime, clockTrig.process(inputs[CLOCK_INPUT].getVoltage()), 1);
			if (folger.period > 0.f) sek = folger.period * NOTEN_VIERTEL[note(v)];
		}
		sek *= std::pow(2.f, clamp(inputs[TIME_INPUT].getVoltage(), -5.f, 5.f));
		sek = clamp(sek, 0.001f, 4.f);
		float inL = inputs[L_INPUT].getVoltage() / 5.f;
		float inR = inputs[R_INPUT].isConnected() ? inputs[R_INPUT].getVoltage() / 5.f : inL;
		float wl, wr;
		kern.process(inL, inR, sek, params[FB_PARAM].getValue(), params[COLOR_PARAM].getValue(), params[PING_PARAM].getValue() > 0.5f,
		             args.sampleRate, wl, wr);
		float mix = params[MIX_PARAM].getValue();
		outputs[L_OUTPUT].setVoltage(5.f * (inL * (1.f - mix) + wl * mix));
		outputs[R_OUTPUT].setVoltage(5.f * (inR * (1.f - mix) + wr * mix));
	}
};

struct ZeitQuantity : ParamQuantity {
	std::string getDisplayValueString() override {
		Echo* m = dynamic_cast<Echo*>(module);
		if (m && m->inputs[Echo::CLOCK_INPUT].isConnected()) return NOTEN_NAME[Echo::note(getValue())];
		float s = Echo::sekunden(getValue());
		return s < 1.f ? string::f("%.0f ms", s * 1000.f) : string::f("%.2f s", s);
	}
	std::string getUnit() override { return ""; }
};

Echo::Echo() {
	config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
	configParam<ZeitQuantity>(TIME_PARAM, 0.f, 1.f, 0.78f, "Zeit (mit TAKT: Notenwert)");
	configParam(FB_PARAM, 0.f, 1.05f, 0.4f, "Wiederholungen (Rückkopplung)", " %", 0.f, 100.f);
	configParam(COLOR_PARAM, 0.f, 1.f, 0.5f, "Farbe (dunkel → hell)", " %", 0.f, 100.f);
	configParam(MIX_PARAM, 0.f, 1.f, 0.35f, "Mischung (trocken → nur Echo)", " %", 0.f, 100.f);
	configSwitch(PING_PARAM, 0.f, 1.f, 0.f, "Ping-Pong", {"aus", "an (Echo springt links/rechts)"});
	configInput(L_INPUT, "Eingang links");
	configInput(R_INPUT, "Eingang rechts (offen = links)");
	configInput(CLOCK_INPUT, "Takt (1 Impuls je Viertel)");
	configInput(TIME_INPUT, "Zeit-CV (1 V = doppelt so lang)");
	configOutput(L_OUTPUT, "Ausgang links");
	configOutput(R_OUTPUT, "Ausgang rechts");
	configBypass(L_INPUT, L_OUTPUT);
	configBypass(R_INPUT, R_OUTPUT);
}

struct EchoWidget : ModuleWidget {
	EchoWidget(Echo* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Echo.svg")));
		using namespace clee;
		addParam(createParamCentered<KnobGrossK>(mm(L::TIME_PARAM.x, L::TIME_PARAM.y), module, Echo::TIME_PARAM));
		addParam(createParamCentered<KnobGrossK>(mm(L::FB_PARAM.x, L::FB_PARAM.y), module, Echo::FB_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::COLOR_PARAM.x, L::COLOR_PARAM.y), module, Echo::COLOR_PARAM));
		addParam(createParamCentered<KnobK>(mm(L::MIX_PARAM.x, L::MIX_PARAM.y), module, Echo::MIX_PARAM));
		addParam(createParamCentered<TasterK>(mm(L::PING_PARAM.x, L::PING_PARAM.y), module, Echo::PING_PARAM));
		addInput(createInputCentered<Buchse>(mm(L::L_IN.x, L::L_IN.y), module, Echo::L_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::R_IN.x, L::R_IN.y), module, Echo::R_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::CLOCK_IN.x, L::CLOCK_IN.y), module, Echo::CLOCK_INPUT));
		addInput(createInputCentered<Buchse>(mm(L::TIME_IN.x, L::TIME_IN.y), module, Echo::TIME_INPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::L_OUT.x, L::L_OUT.y), module, Echo::L_OUTPUT));
		addOutput(createOutputCentered<Buchse>(mm(L::R_OUT.x, L::R_OUT.y), module, Echo::R_OUTPUT));
	}
};

Model* modelEcho = createModel<Echo, EchoWidget>("Echo");
