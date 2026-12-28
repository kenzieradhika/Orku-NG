CXX ?= g++
CXXFLAGS ?= -O2 -Wall -Wextra
HEADERS = src/project.hpp src/text_ops.hpp src/parser.hpp src/engine.hpp src/value.hpp src/native_api.hpp src/ir.hpp src/optimizer.hpp
.PHONY: test clean
orku: src/main.cpp src/codegen.hpp src/build.hpp $(HEADERS) build/resources.o
	$(CXX) $(CXXFLAGS) -std=c++20 -static src/main.cpp build/resources.o -Wl,-z,noexecstack -o $@
build/runtime.o: src/native_runtime.cpp src/native_api.hpp src/decimal.hpp src/text_ops.hpp
	mkdir -p build
	$(CXX) -Os -Wall -Wextra -std=c++20 -fpie -ffreestanding -fno-stack-protector -fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-jump-tables -c $< -o $@
build/runtime.bin: build/runtime.o src/runtime.ld
	ld -T src/runtime.ld --oformat binary $< -o $@
build/resources.o: build/runtime.bin
	ld -r -b binary $< -o $@
	objcopy --rename-section .data=.rodata,alloc,load,readonly,data,contents $@
test: orku
	python3 tests/run.py
	python3 tests/regression.py
	python3 tests/native.py
	python3 tests/backend.py
	python3 tests/projects.py
	python3 tests/linguist.py
clean:
	rm -f orku build/runtime.o build/resources.o build/runtime.bin
