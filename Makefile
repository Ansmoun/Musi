CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra -std=c11 -D_DEFAULT_SOURCE
SRC     := $(wildcard src/*.c)
OBJ     := $(patsubst src/%.c,build/%.o,$(SRC))
BIN     := build/musi

RAYLIB_INCLUDE ?= $(shell pkg-config --variable=includedir raylib 2>/dev/null)
RAYLIB_CFLAGS := $(shell pkg-config --cflags raylib 2>/dev/null)
RAYLIB_LIBS   := $(shell pkg-config --libs raylib 2>/dev/null)
ifeq ($(RAYLIB_LIBS),)
RAYLIB_LIBS := -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
endif
ifneq ($(RAYLIB_INCLUDE),)
RAYLIB_CFLAGS += -I$(RAYLIB_INCLUDE)
endif

.PHONY: all clean test

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ) $(RAYLIB_LIBS)

build/%.o: src/%.c src/*.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(RAYLIB_CFLAGS) -c src/$*.c -o $@

test: build/test_analysis build/test_audio
	./build/test_analysis
	./build/test_audio

build/test_analysis: tests/test_analysis.c src/analysis.c src/analysis.h
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ tests/test_analysis.c src/analysis.c -lm

build/test_audio: tests/test_audio.c src/audio.c src/analysis.c src/util.c src/*.h tests/raylib_stubs.c
	@mkdir -p build
	$(CC) $(CFLAGS) -I $(RAYLIB_INCLUDE) -o $@ tests/test_audio.c src/audio.c \
		src/analysis.c src/util.c tests/raylib_stubs.c -lm

clean:
	rm -rf build
