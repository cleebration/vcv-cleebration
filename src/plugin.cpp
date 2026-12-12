#include "plugin.hpp"

Plugin* pluginInstance;

void init(Plugin* p) {
	pluginInstance = p;
	p->addModel(modelBlende);
	p->addModel(modelTon);
	p->addModel(modelSieb);
	p->addModel(modelBogen);
	p->addModel(modelPegel);
	p->addModel(modelTakt);
	p->addModel(modelWelle);
	p->addModel(modelSchritte);
	p->addModel(modelLeiter);
	p->addModel(modelTango);
	p->addModel(modelZufall);
	p->addModel(modelAkkord);
	p->addModel(modelDirigent);
	p->addModel(modelBalg);
	p->addModel(modelSaite);
	p->addModel(modelEcho);
	p->addModel(modelRaum);
	p->addModel(modelMitschnitt);
	p->addModel(modelBruecke);
}
