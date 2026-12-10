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

ifeq ($(OS),Windows_NT)
USERHOME := $(subst \,/,$(USERPROFILE))
else
USERHOME := $(HOME)
endif

STM8FLASH ?= $(USERHOME)/.platformio/packages/tool-stm8flash/stm8flash$(EXE)
STM8FLASH_PROG := stlinkv2
STM8_PART := stm8s103f3
IHX := $(BUILD)/godzilla.ihx

.PHONY: all test test-rest flash clean

all: $(BUILD)/godzilla.ihx

$(BUILD):
	mkdir "$(BUILD)"

$(BUILD)/main.rel: src/main.c src/flame.h src/brightness.h src/rest.h | $(BUILD)
	"$(SDCC)" $(SDCCFLAGS) -c -o $@ src/main.c

$(BUILD)/flame.rel: src/flame.c src/flame.h | $(BUILD)
	"$(SDCC)" $(SDCCFLAGS) -c -o $@ src/flame.c

$(BUILD)/rest.rel: src/rest.c src/rest.h | $(BUILD)
	"$(SDCC)" $(SDCCFLAGS) -c -o $@ src/rest.c

$(BUILD)/brightness.rel: src/brightness.c src/brightness.h | $(BUILD)
	"$(SDCC)" $(SDCCFLAGS) -c -o $@ src/brightness.c

$(BUILD)/godzilla.ihx: $(BUILD)/main.rel $(BUILD)/flame.rel $(BUILD)/rest.rel $(BUILD)/brightness.rel
	"$(SDCC)" $(LINKFLAGS) -o $@ $(BUILD)/main.rel $(BUILD)/flame.rel $(BUILD)/rest.rel $(BUILD)/brightness.rel

flash: $(IHX)
	"$(STM8FLASH)" -c $(STM8FLASH_PROG) -p $(STM8_PART) -w $(IHX)
	"$(STM8FLASH)" -c $(STM8FLASH_PROG) -p $(STM8_PART) -v $(IHX)

test: $(BUILD)/test_flame$(EXE)
	$(BUILD)/test_flame$(EXE)

test-rest: $(BUILD)/test_rest$(EXE)
	$(BUILD)/test_rest$(EXE)

$(BUILD)/test_flame$(EXE): test/test_flame.c src/flame.c src/flame.h | $(BUILD)
	"$(CC)" $(CFLAGS) -o $@ test/test_flame.c src/flame.c

$(BUILD)/test_rest$(EXE): test/test_rest.c src/rest.c src/rest.h | $(BUILD)
	"$(CC)" $(CFLAGS) -o $@ test/test_rest.c src/rest.c

clean:
	rm -rf $(BUILD)
