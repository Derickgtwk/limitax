NAME = Portadora
FILES_DSP = PortadoraPlugin.cpp
FILES_UI = PortadoraUI.cpp
DPF_PATH ?= ../dpf
DPF_BUILD_DIR ?= $(CURDIR)/../build
DPF_TARGET_DIR ?= $(CURDIR)/../bin
include $(DPF_PATH)/Makefile.plugins.mk
BUILD_CXX_FLAGS += -std=gnu++17
TARGETS += vst3 clap
all: $(TARGETS)
