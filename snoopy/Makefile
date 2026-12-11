# Snoopy's Revenge - build with:  make        (then run ./snoopy)
CC     = gcc
CFLAGS = -std=c99 -Wall -Wextra -pedantic -O2
INC    = -Isrc -Isrc/core -Isrc/ui -Isrc/plat

ifeq ($(OS),Windows_NT)
  TARGET  = snoopy.exe
  EXE     = .exe
  LDFLAGS = -lm -lws2_32
  NETLIBS = -lws2_32
else
  TARGET  = snoopy
  EXE     =
  LDFLAGS = -lm
  NETLIBS =
endif

SRC    = src/main.c $(wildcard src/core/*.c) $(wildcard src/ui/*.c) $(wildcard src/plat/*.c)
OBJ    = $(patsubst src/%.c,build/%.o,$(SRC))
HDR    = $(wildcard src/core/*.h src/ui/*.h src/plat/*.h)

RULES  = build/core/game.o build/core/level.o build/core/cells.o
SOLVE  = build/core/solver.o $(RULES)
EXTRA  = build/core/share.o build/core/scores.o build/core/hints.o \
         build/core/endless.o build/core/save.o build/core/settings.o $(SOLVE) \
         build/plat/net.o build/plat/platform.o build/plat/pad.o

TOOLS  = ../tools

.PHONY: all run check test clean distclean

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(OBJ) -o $@ $(LDFLAGS)

build/%.o: src/%.c $(HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

$(TOOLS)/solve_bin$(EXE): $(TOOLS)/solve.c $(SOLVE) $(HDR)
	$(CC) $(CFLAGS) $(INC) $(TOOLS)/solve.c $(SOLVE) -o $@

$(TOOLS)/test_bin$(EXE): $(TOOLS)/test_rules.c $(RULES) $(HDR)
	$(CC) $(CFLAGS) $(INC) $(TOOLS)/test_rules.c $(RULES) -o $@

$(TOOLS)/test_extra_bin$(EXE): $(TOOLS)/test_extra.c $(EXTRA) $(HDR)
	$(CC) $(CFLAGS) $(INC) $(TOOLS)/test_extra.c $(EXTRA) -o $@ $(NETLIBS)

# prove every level can be finished (A* solver on the real rules)
check: $(TOOLS)/solve_bin$(EXE)
	$(TOOLS)/solve_bin$(EXE)

# unit tests: the game rules, then sharing, scores, hints, endless & LAN
test: $(TOOLS)/test_bin$(EXE) $(TOOLS)/test_extra_bin$(EXE)
	$(TOOLS)/test_bin$(EXE)
	$(TOOLS)/test_extra_bin$(EXE)

# remove build artifacts and compiled binaries (keeps userdata/)
clean:
	rm -rf build snoopy snoopy.exe \
	       $(TOOLS)/solve_bin $(TOOLS)/solve_bin.exe \
	       $(TOOLS)/test_bin $(TOOLS)/test_bin.exe \
	       $(TOOLS)/test_extra_bin $(TOOLS)/test_extra_bin.exe \
	       _testwork

# remove build artifacts AND runtime saves, scores, settings & shared levels
distclean: clean
	rm -rf userdata shared
