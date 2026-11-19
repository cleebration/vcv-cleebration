# cleebration Rack – VCV Rack 2 Plugin
RACK_DIR ?= ../..

FLAGS += -Isrc
CFLAGS +=
CXXFLAGS +=
LDFLAGS +=

SOURCES += $(wildcard src/*.cpp)

DISTRIBUTABLES += res
DISTRIBUTABLES += $(wildcard LICENSE*)
DISTRIBUTABLES += $(wildcard presets)
DISTRIBUTABLES += demo

# „make test“ und „make panels“ gehen auch ohne Rack SDK
ifeq ($(filter-out test panels,$(MAKECMDGOALS))$(MAKECMDGOALS),)
include $(RACK_DIR)/plugin.mk
else ifneq ($(filter-out test panels,$(MAKECMDGOALS)),)
include $(RACK_DIR)/plugin.mk
endif

.PHONY: test panels
test:
	$(MAKE) -C tests

panels:
	python3 tools/gen_panels.py
