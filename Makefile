CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra -std=c11 -D_DEFAULT_SOURCE
SRC     := $(wildcard src/*.c)
OBJ     := $(patsubst src/%.c,build/%.o,$(SRC))
BIN     := build/musi

# Ruta a raylib:
#   - instalada en el sistema: make
#   - compilada en un directorio propio (sin instalar):
#       make RAYLIB_INCLUDE=/ruta/raylib/src RAYLIB_LIB_PATH=/ruta/raylib/build/raylib/libraylib.so
RAYLIB_INCLUDE ?= $(shell pkg-config --variable=includedir raylib 2>/dev/null)
RAYLIB_CFLAGS  := $(shell pkg-config --cflags raylib 2>/dev/null)
RAYLIB_LIBS    := $(shell pkg-config --libs raylib 2>/dev/null)
ifeq ($(RAYLIB_LIBS),)
RAYLIB_LIBS := -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
endif
ifneq ($(RAYLIB_INCLUDE),)
RAYLIB_CFLAGS += -I$(RAYLIB_INCLUDE)
endif

ifneq ($(RAYLIB_LIB_PATH),)
ifeq ($(RAYLIB_INCLUDE),)
RAYLIB_CFLAGS += -I$(dir $(RAYLIB_LIB_PATH))../../src
RAYLIB_CFLAGS += -I$(dir $(RAYLIB_LIB_PATH))../../include
else
RAYLIB_CFLAGS += -I$(RAYLIB_INCLUDE)
endif
RAYLIB_LIBS := $(RAYLIB_LIB_PATH) -lGL -lm -lpthread -ldl -lrt -lX11
RAYLIB_RPATH := -Wl,-rpath,$(dir $(RAYLIB_LIB_PATH))
endif

.PHONY: all clean test android-check

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ) $(RAYLIB_LIBS) $(RAYLIB_RPATH)

build/%.o: src/%.c src/*.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(RAYLIB_CFLAGS) -c src/$*.c -o $@

test: build/test_analysis build/test_audio build/test_pcm_buffer build/test_platform_input
	./build/test_analysis
	./build/test_audio
	./build/test_pcm_buffer
	./build/test_platform_input

probe: build/audio_probe
	./build/audio_probe

bench: build/chart_bench
	./build/chart_bench

build/chart_bench: tools/chart_bench.c src/analysis.c src/audio.c src/pcm_buffer.c src/util.c src/diag.c src/*.h tests/raylib_stubs.c
	@mkdir -p build
	$(CC) $(CFLAGS) -I $(RAYLIB_INCLUDE) -o $@ tools/chart_bench.c src/analysis.c \
		src/audio.c src/pcm_buffer.c src/util.c src/diag.c tests/raylib_stubs.c -lm

build/audio_probe: tools/audio_probe.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(RAYLIB_CFLAGS) -o $@ tools/audio_probe.c $(RAYLIB_LIBS) $(RAYLIB_RPATH)

build/test_analysis: tests/test_analysis.c src/analysis.c src/analysis.h
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ tests/test_analysis.c src/analysis.c -lm

build/test_audio: tests/test_audio.c src/audio.c src/pcm_buffer.c src/analysis.c src/cover.c src/util.c src/diag.c src/*.h tests/raylib_stubs.c
	@mkdir -p build
	$(CC) $(CFLAGS) -I $(RAYLIB_INCLUDE) -o $@ tests/test_audio.c src/audio.c \
		src/pcm_buffer.c src/analysis.c src/cover.c src/util.c src/diag.c tests/raylib_stubs.c -lm

build/test_pcm_buffer: tests/test_pcm_buffer.c src/pcm_buffer.c src/pcm_buffer.h
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ tests/test_pcm_buffer.c src/pcm_buffer.c -lm

build/test_platform_input: tests/test_platform_input.c src/platform_input.c src/platform_input.h src/diag.c src/diag.h tests/raylib_stubs.c
	@mkdir -p build
	$(CC) $(CFLAGS) -I $(RAYLIB_INCLUDE) -o $@ tests/test_platform_input.c \
		src/platform_input.c src/diag.c tests/raylib_stubs.c -lm

# Verifica que la unidad Android (MediaCodec) compila sin warnings sin NDK:
# cabeceras stub en tests/android-stub (solo declaraciones, sin implementacion).
android-check:
	$(CC) $(CFLAGS) -DPLATFORM_ANDROID -I $(RAYLIB_INCLUDE) -I tests/android-stub \
		-fsyntax-only src/audio.c
	$(CC) $(CFLAGS) -DPLATFORM_ANDROID -fsyntax-only src/pcm_buffer.c
	$(CC) $(CFLAGS) -DPLATFORM_ANDROID -I $(RAYLIB_INCLUDE) -I tests/android-stub \
		-fsyntax-only src/platform_input.c

clean:
	rm -rf build
