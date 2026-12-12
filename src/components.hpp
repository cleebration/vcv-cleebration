// Eigene Bauteile im cleebration-Look (keine Component-Library-Grafiken → kommerziell frei nutzbar).
#pragma once
#include "plugin.hpp"
#include <functional>

namespace clee {

inline Vec mm(float x, float y) { return mm2px(Vec(x, y)); }

static const NVGcolor ACCENT = nvgRGB(0xf2, 0x9e, 0x38);

struct KnobGross : app::SvgKnob {
	KnobGross() {
		minAngle = -0.8333f * M_PI;
		maxAngle = 0.8333f * M_PI;
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/KnobGross.svg")));
		shadow->opacity = 0.f;
	}
};

struct Knob : app::SvgKnob {
	Knob() {
		minAngle = -0.8333f * M_PI;
		maxAngle = 0.8333f * M_PI;
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/Knob.svg")));
		shadow->opacity = 0.f;
	}
};

// Rastknopf für Modus-Wahl (4 Stellungen auf ±135°, passend zur Frontplatte)
struct KnobModus : Knob {
	KnobModus() {
		minAngle = -0.75f * M_PI;
		maxAngle = 0.75f * M_PI;
	}
};

struct Trimmer : app::SvgKnob {
	Trimmer() {
		minAngle = -0.8333f * M_PI;
		maxAngle = 0.8333f * M_PI;
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/Trimmer.svg")));
		shadow->opacity = 0.f;
	}
};

struct Buchse : app::SvgPort {
	Buchse() {
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/Buchse.svg")));
		shadow->opacity = 0.f;
	}
};

struct Taster : app::SvgSwitch {
	Taster() {
		momentary = false;
		shadow->opacity = 0.f;
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/components/Taster0.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/components/Taster1.svg")));
	}
};

// Leuchte (Code-gezeichnet, 2,2 mm)
struct Leuchte : app::ModuleLightWidget {
	Leuchte() {
		box.size = mm2px(Vec(2.2f, 2.2f));
		bgColor = nvgRGB(0x12, 0x13, 0x18);
		borderColor = nvgRGBA(0, 0, 0, 0x60);
		addBaseColor(ACCENT);
	}
};

// ---------------------------------------------------------------- Familie „Zeit“ (Stufe 2, türkis)
static const NVGcolor ACCENT_ZEIT = nvgRGB(0x5c, 0xc8, 0xb8);

struct KnobGrossZ : KnobGross {
	KnobGrossZ() { setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/KnobGross_Zeit.svg"))); }
};

struct KnobZ : Knob {
	KnobZ() { setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/Knob_Zeit.svg"))); }
};

// Rastknopf für 4 Stellungen (±135°) in Türkis
struct KnobModusZ : KnobZ {
	KnobModusZ() {
		minAngle = -0.75f * M_PI;
		maxAngle = 0.75f * M_PI;
	}
};

struct TasterZ : app::SvgSwitch {
	TasterZ() {
		momentary = false;
		shadow->opacity = 0.f;
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/components/Taster0_Zeit.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/components/Taster1_Zeit.svg")));
	}
};

// Taster, der nur gedrückt gehalten aktiv ist (z. B. RESET)
struct TasterKurzZ : TasterZ {
	TasterKurzZ() { momentary = true; }
};

struct LeuchteZ : Leuchte {
	LeuchteZ() {
		baseColors.clear();
		addBaseColor(ACCENT_ZEIT);
	}
};

// ---------------------------------------------------------------- Familie „Werk“ (Stufe 3, flieder)
static const NVGcolor ACCENT_WERK = nvgRGB(0xc7, 0x9b, 0xf2);

struct KnobGrossW : KnobGross {
	KnobGrossW() { setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/KnobGross_Werk.svg"))); }
};

struct KnobW : Knob {
	KnobW() { setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/Knob_Werk.svg"))); }
};

struct TasterW : app::SvgSwitch {
	TasterW() {
		momentary = false;
		shadow->opacity = 0.f;
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/components/Taster0_Werk.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/components/Taster1_Werk.svg")));
	}
};

struct TasterKurzW : TasterW {
	TasterKurzW() { momentary = true; }
};

struct LeuchteW : Leuchte {
	LeuchteW() {
		baseColors.clear();
		addBaseColor(ACCENT_WERK);
	}
};

// ---------------------------------------------------------------- Familie „Klang“ (Stufe 4, koralle)
static const NVGcolor ACCENT_KLANG = nvgRGB(0xef, 0x8a, 0x6d);

struct KnobGrossK : KnobGross {
	KnobGrossK() { setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/KnobGross_Klang.svg"))); }
};

struct KnobK : Knob {
	KnobK() { setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/Knob_Klang.svg"))); }
};

struct TasterK : app::SvgSwitch {
	TasterK() {
		momentary = false;
		shadow->opacity = 0.f;
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/components/Taster0_Klang.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/components/Taster1_Klang.svg")));
	}
};

// ---------------------------------------------------------------- Familie „Brücke“ (Stufe 5, blau)
static const NVGcolor ACCENT_BRUECKE = nvgRGB(0x6f, 0xa8, 0xf2);

struct KnobGrossB : KnobGross {
	KnobGrossB() { setSvg(Svg::load(asset::plugin(pluginInstance, "res/components/KnobGross_Bruecke.svg"))); }
};

struct TasterB : app::SvgSwitch {
	TasterB() {
		momentary = false;
		shadow->opacity = 0.f;
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/components/Taster0_Bruecke.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/components/Taster1_Bruecke.svg")));
	}
};

struct TasterKurzB : TasterB {
	TasterKurzB() { momentary = true; }
};

struct LeuchteB : Leuchte {
	LeuchteB() {
		baseColors.clear();
		addBaseColor(ACCENT_BRUECKE);
	}
};

// Zweizeilige Textanzeige (leuchtet auch bei abgedunkeltem Raum). zeile(0) groß, zeile(1) klein.
struct Anzeige : widget::Widget {
	std::function<std::string(int)> zeile;
	NVGcolor farbe = ACCENT_BRUECKE;

	// Text in die Breite einpassen: zu lange Zeilen werden kleiner geschrieben (bis 60 %), dann abgeschnitten
	void zeichne(const DrawArgs& args, const std::string& t, float groesse, float y) {
		float platz = box.size.x - 12.f;
		nvgFontSize(args.vg, groesse);
		float b[4];
		float w = nvgTextBounds(args.vg, 0.f, 0.f, t.c_str(), NULL, b);
		if (w > platz) nvgFontSize(args.vg, std::max(groesse * 0.6f, groesse * platz / w));
		nvgSave(args.vg);
		nvgScissor(args.vg, 0.f, 0.f, box.size.x - 4.f, box.size.y);
		nvgText(args.vg, 6.f, y, t.c_str(), NULL);
		nvgRestore(args.vg);
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer == 1 && zeile) {
			std::shared_ptr<window::Font> font = APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));
			if (font && font->handle >= 0) {
				nvgFontFaceId(args.vg, font->handle);
				nvgFillColor(args.vg, farbe);
				nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
				zeichne(args, zeile(0), 14.f, box.size.y * 0.34f);
				zeichne(args, zeile(1), 10.f, box.size.y * 0.74f);
			}
		}
		Widget::drawLayer(args, layer);
	}
};

} // namespace clee
