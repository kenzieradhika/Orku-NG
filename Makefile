CXX ?= g++
CXXFLAGS ?= -O2 -Wall -Wextra
HEADERS = src/parser.hpp src/engine.hpp src/value.hpp
.PHONY: test clean
orku: src/main.cpp src/codegen.hpp src/build.hpp $(HEADERS) build/resources.o
	$(CXX) $(CXXFLAGS) -std=c++20 src/main.cpp build/resources.o -Wl,-z,noexecstack -o $@
build/runtime.o: src/native_runtime.cpp src/native_api.hpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++20 -ffunction-sections -fdata-sections -c $< -o $@
build/resources.o: build/runtime.o src/native_api.hpp
	ld -r -b binary $^ -o $@
	objcopy --rename-section .data=.rodata,alloc,load,readonly,data,contents $@
test: orku
	python3 tests/run.py
	python3 tests/regression.py
	python3 tests/native.py
clean:
	rm -f orku build/runtime.o build/resources.o
