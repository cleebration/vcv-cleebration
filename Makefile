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

include $(RACK_DIR)/plugin.mk

.PHONY: test panels
test:
	$(MAKE) -C tests

panels:
	python3 tools/gen_panels.py
