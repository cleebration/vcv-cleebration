// Blende – Leerplatte (3 TE) mit cleebration-Logo
#include "plugin.hpp"

struct BlendeWidget : ModuleWidget {
	BlendeWidget(Module* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Blende.svg")));
	}
};

Model* modelBlende = createModel<Module, BlendeWidget>("Blende");
