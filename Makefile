CC := gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2 -g
CPPFLAGS ?= -Iinclude
LDFLAGS ?=

# GNU make on Windows still reports OS=Windows_NT, so the binaries need the
# .exe suffix for the run/test recipes to find them. Under WSL/Linux the
# suffix is empty.
ifeq ($(OS),Windows_NT)
EXE := .exe
else
EXE :=
endif

TARGET := neuromini$(EXE)
TEST_TARGET := tests/test_neu$(EXE)

SRCS := $(wildcard src/*.c)
OBJS := $(SRCS:.c=.o)
DEPS := $(OBJS:.o=.d)

# Everything except the CLI entry point, reused by the test binary.
LIB_SRCS := $(filter-out src/main.c,$(SRCS))
LIB_OBJS := $(LIB_SRCS:.c=.o)

.PHONY: all clean run smoke test check

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJS) -o $@

# -MMD -MP keeps header dependencies accurate, so editing a header rebuilds
# every object that includes it.
src/%.o: src/%.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(TEST_TARGET): tests/test_neu.c $(LIB_OBJS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) tests/test_neu.c $(LIB_OBJS) -o $@

run: $(TARGET)
	./$(TARGET)

smoke: $(TARGET)
	./$(TARGET) < tests/smoke_input.txt

test: $(TEST_TARGET)
	./$(TEST_TARGET)

check: test smoke

clean:
	rm -f $(TARGET) $(TEST_TARGET) $(OBJS) $(DEPS)

-include $(DEPS)
