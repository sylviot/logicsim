CC      = gcc
CFLAGS  = -std=c99 -Wall -Wextra -O2 \
          -Iinclude \
          -I/c/msys64/mingw64/include
LDFLAGS = -L/c/msys64/mingw64/lib -lmingw32 -lSDL2main -lSDL2 -lm

# ── Aplicação principal ────────────────────────────────────────────
SRCS   = src/main.c src/draw.c src/sim.c src/persist.c src/canvas.c
TARGET = logicsim.exe

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

# ── Testes unitários ───────────────────────────────────────────────
TEST_TARGET = test_sim.exe
TEST_SRCS   = tests/test_sim.c src/sim.c src/canvas.c

$(TEST_TARGET): $(TEST_SRCS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

# ── Limpeza ───────────────────────────────────────────────────────
clean:
	rm -f $(TARGET) $(TEST_TARGET)

.PHONY: all test clean
