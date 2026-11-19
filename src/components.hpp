// Eigene Bauteile im cleebration-Look (keine Component-Library-Grafiken → kommerziell frei nutzbar).
#pragma once
#include "plugin.hpp"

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

} // namespace clee
