# ── Regex → NFA → DFA  ──────────────────────────────────────────────────
# Usage:
#   make          Build the executable
#   make run      Build and run
#   make viz      Render dot files to PNG (requires Graphviz)
#   make clean    Remove build artifacts and dot/png files

CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11 -O2
TARGET  = regex
SRCS    = main.c nfa.c dfa.c
OBJS    = $(SRCS:.c=.o)

# Windows (MSYS2) / Linux / macOS auto-detect
ifeq ($(OS), Windows_NT)
    EXE = $(TARGET).exe
    RM  = del /Q
else
    EXE = $(TARGET)
    RM  = rm -f
endif

.PHONY: all run viz clean

all: $(EXE)

$(EXE): $(SRCS) nfa.h dfa.h
	$(CC) $(CFLAGS) -o $@ $(SRCS)
	@echo "Build successful: $@"

run: $(EXE)
	./$(EXE)

viz:
	@command -v dot >/dev/null 2>&1 || { echo "Graphviz 'dot' not found. Install it first."; exit 1; }
	dot -Tpng nfa.dot     -o nfa.png     && echo "Generated nfa.png"
	dot -Tpng dfa.dot     -o dfa.png     && echo "Generated dfa.png"
	dot -Tpng min_dfa.dot -o min_dfa.png && echo "Generated min_dfa.png"

clean:
	$(RM) $(EXE) *.o *.dot *.png 2>/dev/null || true

help:
	@echo "Targets: all  run  viz  clean"
