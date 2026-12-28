CXX ?= g++
CXXFLAGS ?= -O2 -Wall -Wextra
HEADERS = src/parser.hpp src/engine.hpp src/value.hpp src/native_api.hpp src/ir.hpp src/optimizer.hpp
.PHONY: clean
build/reference: src/main.cpp src/codegen.hpp src/build.hpp $(HEADERS) build/resources.o
	$(CXX) $(CXXFLAGS) -std=c++20 -static src/main.cpp build/resources.o -Wl,-z,noexecstack -o $@
build/runtime.o: src/native_runtime.cpp src/native_api.hpp src/decimal.hpp
	mkdir -p build
	$(CXX) -Os -Wall -Wextra -std=c++20 -fpie -ffreestanding -fno-stack-protector -fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-jump-tables -c $< -o $@
build/runtime.bin: build/runtime.o src/runtime.ld
	ld -T src/runtime.ld --oformat binary $< -o $@
build/resources.o: build/runtime.bin
	ld -r -b binary $< -o $@
	objcopy --rename-section .data=.rodata,alloc,load,readonly,data,contents $@
clean:
	rm -f build/reference build/runtime.o build/resources.o build/runtime.bin
