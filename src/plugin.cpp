#include "plugin.hpp"

Plugin* pluginInstance;

void init(Plugin* p) {
	pluginInstance = p;
	p->addModel(modelBlende);
	p->addModel(modelTon);
	p->addModel(modelSieb);
	p->addModel(modelBogen);
	p->addModel(modelPegel);
}
