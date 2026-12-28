CXX ?= g++
CXXFLAGS ?= -O2 -Wall -Wextra
.PHONY: test clean
orku: src/main.cpp src/parser.hpp src/engine.hpp src/value.hpp
	$(CXX) $(CXXFLAGS) -std=c++20 src/main.cpp -o $@
test: orku
	python3 tests/run.py
	python3 tests/regression.py
clean:
	rm -f orku
