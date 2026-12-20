# 三国杀 · 极简版 正式版 1.2 —— 多文件工程 Makefile
# 用法：
#   make / mingw32-make   编译生成 sgs.exe（Windows）或 sgs（其他平台）
#   make run              编译并运行游戏
#   make test             编译并运行 smoke_test + sgs_selftest --verify + 小规模 ai/script fuzz
#   make fuzz             编译并运行 sgs_selftest fuzz（AI 自对弈）
#   make clean            清理构建产物（build/、可执行文件、依赖文件）

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wshadow -O2
LDFLAGS  ?=

ifeq ($(OS),Windows_NT)
SGS_STATIC ?= 1
ifeq ($(SGS_STATIC),1)
STATIC_LDFLAGS := -static
endif
endif

SRC        := $(wildcard src/*.cpp)
OBJ        := $(patsubst src/%.cpp,build/%.o,$(SRC))
TEST_SRC   := tests/smoke_test.cpp
TEST_OBJ   := $(patsubst tests/%.cpp,build/%.o,$(TEST_SRC))
SELFTEST_SRC := tests/selftest.cpp tests/selftest_rules.cpp tests/selftest_rules_faq.cpp tests/selftest_identity.cpp tests/selftest_ai.cpp tests/selftest_audit.cpp tests/selftest_arch.cpp
SELFTEST_OBJ := $(patsubst tests/%.cpp,build/%.o,$(SELFTEST_SRC))
CORE_OBJ   := $(filter-out build/main.o,$(OBJ))
TARGET     := sgs
TEST_BIN   := smoke_test
SELFTEST_BIN := sgs_selftest

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(STATIC_LDFLAGS) -o $@ $^

build/%.o: src/%.cpp | build
	$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<

build/%.o: tests/%.cpp | build
	$(CXX) $(CXXFLAGS) -Isrc -MMD -MP -c -o $@ $<

$(TEST_BIN): $(TEST_OBJ) $(CORE_OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(STATIC_LDFLAGS) -o $@ $^

$(SELFTEST_BIN): $(SELFTEST_OBJ) $(CORE_OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(STATIC_LDFLAGS) -o $@ $^

build:
	mkdir -p build

run: $(TARGET)
	./$(TARGET)

test: $(TEST_BIN) $(SELFTEST_BIN)
	./$(TEST_BIN)
	./$(SELFTEST_BIN) --verify
	./$(SELFTEST_BIN) --fuzz --games 3 --mode all --policy ai --seed 1 --out build/failures
	./$(SELFTEST_BIN) --fuzz --games 3 --mode all --policy script --seed 1 --out build/failures

fuzz: $(SELFTEST_BIN)
	./$(SELFTEST_BIN) --fuzz --games 20 --mode all --policy ai --seed 1 --out failures

clean:
	rm -rf build $(TARGET) $(TARGET).exe $(TEST_BIN) $(TEST_BIN).exe $(SELFTEST_BIN) $(SELFTEST_BIN).exe

-include $(OBJ:.o=.d) $(TEST_OBJ:.o=.d) $(SELFTEST_OBJ:.o=.d)

.PHONY: all run test fuzz clean
