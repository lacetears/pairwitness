CXX ?= c++
CPPFLAGS += -Iinclude
CXXFLAGS ?= -O3
FLAGS = -std=c++20 -Wall -Wextra -Wpedantic -Werror -pthread
BUILD ?= build
LIB = $(BUILD)/solver.o

.PHONY: all demo
all: $(BUILD)/pairwitness

$(BUILD)/pairwitness: $(BUILD)/cli.o $(LIB)
	$(CXX) $(FLAGS) $(CXXFLAGS) $^ -o $@

demo: all
	$(BUILD)/pairwitness examples/ledger.csv examples/bank.csv --witness A X

$(BUILD):
	mkdir -p $@

$(BUILD)/%.o: src/%.cpp include/pairwitness.hpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(FLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD)/oracle: tests/oracle.cpp $(LIB)
	$(CXX) $(CPPFLAGS) $(FLAGS) $(CXXFLAGS) $^ -o $@

.PHONY: test
test: all $(BUILD)/oracle
	$(BUILD)/oracle
	python3 tests/cli.py $(BUILD)/pairwitness

$(BUILD)/dense: bench/dense.cpp $(LIB)
	$(CXX) $(CPPFLAGS) $(FLAGS) $(CXXFLAGS) $^ -o $@

.PHONY: bench asan tsan analyze
bench: all $(BUILD)/dense
	$(BUILD)/dense
	python3 bench/batch.py $(BUILD)/pairwitness --runs 100
	python3 bench/batch.py $(BUILD)/pairwitness --groups 100 --size 20 --runs 100
	python3 bench/batch.py $(BUILD)/pairwitness --groups 100 --size 20 --runs 100 --workers 4
	python3 bench/batch.py $(BUILD)/pairwitness --groups 1 --size 200 --runs 100

asan:
	$(MAKE) BUILD=build/asan CXXFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer" test

tsan:
	$(MAKE) BUILD=build/tsan CXXFLAGS="-O1 -g -fsanitize=thread" build/tsan/oracle
	build/tsan/oracle

analyze:
	clang++ -std=c++20 -Iinclude --analyze -Xanalyzer -analyzer-output=text src/solver.cpp src/cli.cpp

$(BUILD)/cli.o: src/records.hpp

$(BUILD)/stages: bench/stages.cpp $(LIB) src/records.hpp
	$(CXX) $(CPPFLAGS) -Isrc $(FLAGS) $(CXXFLAGS) bench/stages.cpp $(LIB) -o $@

.PHONY: stages
stages: $(BUILD)/stages
	python3 bench/stages.py $(BUILD)/stages
