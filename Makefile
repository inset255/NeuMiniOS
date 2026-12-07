CC := gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2 -g

# -std=c11 是"严格 ANSI 模式"，glibc 会把 fork / execl / waitpid / kill / opendir
# 这些 POSIX 函数藏起来（只留标准 C 的）。加这个宏把 POSIX 2008 打开，
# 否则编译会报 "implicit declaration of function 'kill'"。
# 这也是为什么不能用 c99 编译这个工程。
CPPFLAGS ?= -Iinclude -D_POSIX_C_SOURCE=200809L
LDFLAGS ?=

# GNU make on Windows still reports OS=Windows_NT, so the binary needs the .exe
# suffix for the run/smoke recipes to find it. Under WSL/Linux it is empty.
ifeq ($(OS),Windows_NT)
EXE := .exe
else
EXE :=
endif

TARGET := neuromini$(EXE)
TEST_TARGET := tests/test_neu$(EXE)

# 两个演示程序，都放进 NeuBoot 装载的 disk/ 文件夹：
#   helloworld  打印 Hello World 后立刻结束 → 演示 run 真的执行程序（Guide S11）
#   worker      打印一行后睡 30 秒         → 演示 plist / stop
DEMO_PROGS := disk/helloworld$(EXE) disk/worker$(EXE)

SRCS := $(wildcard src/*.c)
OBJS := $(SRCS:.c=.o)
DEPS := $(OBJS:.o=.d)

# 除了 CLI 入口（main.c），其余源文件给测试程序复用
LIB_SRCS := $(filter-out src/main.c,$(SRCS))
LIB_OBJS := $(LIB_SRCS:.c=.o)

.PHONY: all clean run smoke test check

all: $(TARGET) $(DEMO_PROGS)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJS) -o $@

# 注意：产物名和源文件名不一样（hello.c -> helloworld），
# 所以这里用显式规则，不能用 disk/%: disk/%.c 的通配规则。
disk/helloworld$(EXE): disk/hello.c
	$(CC) $(CFLAGS) $< -o $@

disk/worker$(EXE): disk/worker.c
	$(CC) $(CFLAGS) $< -o $@

# -MMD -MP keeps header dependencies accurate, so editing a header rebuilds
# every object that includes it.
src/%.o: src/%.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

run: all
	./$(TARGET) disk

smoke: all
	./$(TARGET) disk < tests/smoke_input.txt

$(TEST_TARGET): tests/test_neu.c $(LIB_OBJS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) tests/test_neu.c $(LIB_OBJS) -o $@

test: all $(TEST_TARGET)
	./$(TEST_TARGET)

check: test smoke

clean:
	rm -f $(TARGET) $(TEST_TARGET) $(DEMO_PROGS) $(OBJS) $(DEPS) /tmp/neu_run_*

-include $(DEPS)
