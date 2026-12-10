# FCP PRECISION - motore di mastering e riga di comando
#   make          build/precision (CLI) e build/precisiond (servizio audio dell'app)
#   make test     prove del motore e del multicanale
#   make clean

UNAME := $(shell uname)
ifeq ($(UNAME),Darwin)
ARCHS ?= -arch arm64 -arch x86_64
MINOS ?= -mmacosx-version-min=11.0
endif

CXX      ?= clang++
CXXFLAGS := $(ARCHS) $(MINOS) -O2 -Wall -Wextra -std=c++17 -Iengine/include
BUILD    := build
ifeq ($(UNAME),Darwin)
AUDIOFW  := -framework AudioToolbox -framework CoreAudio -framework CoreFoundation -framework Accelerate
endif

ENGINE_SRC := $(wildcard engine/src/*.cpp)
ENGINE_HDR := $(wildcard engine/include/precision/*.h)

.PHONY: all test clean

all: $(BUILD)/precision $(BUILD)/precisiond

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/precision: tools/precision.cpp $(ENGINE_SRC) $(ENGINE_HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ tools/precision.cpp $(ENGINE_SRC) $(AUDIOFW)

$(BUILD)/precisiond: tools/precisiond.cpp $(ENGINE_SRC) $(ENGINE_HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ tools/precisiond.cpp $(ENGINE_SRC) $(AUDIOFW) -lpthread

$(BUILD)/engine_test: tests/engine_test.cpp $(ENGINE_SRC) $(ENGINE_HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ tests/engine_test.cpp $(ENGINE_SRC) $(AUDIOFW)

# 1.6: multicanale (formati, WAV, catena, limiter collegato, loudness BS.1770-4)
$(BUILD)/multi_test: tests/multi_test.cpp $(ENGINE_SRC) $(ENGINE_HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ tests/multi_test.cpp $(ENGINE_SRC) $(AUDIOFW)

test: $(BUILD)/engine_test $(BUILD)/multi_test
	./$(BUILD)/engine_test
	./$(BUILD)/multi_test

clean:
	rm -rf $(BUILD)

include plugin/plugin.mk
