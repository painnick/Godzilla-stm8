BUILD := build
CFLAGS := -std=c11 -Wall -Wextra -Werror -Isrc
SDCCFLAGS := -mstm8 --std-sdcc99 --opt-code-size
LINKFLAGS := -mstm8 --out-fmt-ihx --code-size 8192 --stack-loc 0x0400

ifeq ($(OS),Windows_NT)
EXE := .exe
else
EXE :=
endif

ifeq ($(wildcard C:/Program Files/SDCC/bin/sdcc.exe),)
SDCC ?= sdcc
else
SDCC ?= C:/Program Files/SDCC/bin/sdcc.exe
export PATH := C:/Program Files/SDCC/bin;$(PATH)
endif

CC ?= gcc
ifneq ($(LOCALAPPDATA),)
TCC := $(subst \,/,$(LOCALAPPDATA))/godzilla-idf-tools/tcc/tcc/tcc.exe
ifneq ($(wildcard $(TCC)),)
CC := $(TCC)
endif
endif

.PHONY: all test clean

all: $(BUILD)/godzilla.ihx

$(BUILD):
	mkdir "$(BUILD)"

$(BUILD)/main.rel: src/main.c src/flame.h | $(BUILD)
	"$(SDCC)" $(SDCCFLAGS) -c -o $@ src/main.c

$(BUILD)/flame.rel: src/flame.c src/flame.h | $(BUILD)
	"$(SDCC)" $(SDCCFLAGS) -c -o $@ src/flame.c

$(BUILD)/godzilla.ihx: $(BUILD)/main.rel $(BUILD)/flame.rel
	"$(SDCC)" $(LINKFLAGS) -o $@ $(BUILD)/main.rel $(BUILD)/flame.rel

test: $(BUILD)/test_flame$(EXE)
	$(BUILD)/test_flame$(EXE)

$(BUILD)/test_flame$(EXE): test/test_flame.c src/flame.c src/flame.h | $(BUILD)
	"$(CC)" $(CFLAGS) -o $@ test/test_flame.c src/flame.c

clean:
	rm -rf $(BUILD)
