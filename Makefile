CXX ?= g++
OPENSSL_LIBS ?= $(shell pkg-config --static --libs openssl)
CXXFLAGS ?= -O2 -Wall -Wextra
HEADERS = src/decimal.hpp src/wasm.hpp src/remote_db.hpp src/transport.hpp src/websocket.hpp src/web.hpp src/sqlite.hpp src/json.hpp src/devtools.hpp src/http.hpp src/project.hpp src/corelib.hpp src/library.hpp src/repl.hpp src/parser.hpp src/engine.hpp src/value.hpp src/native_api.hpp src/ir.hpp src/optimizer.hpp
.PHONY: selfhost test portable test-portable test-wasm test-live-db test-editor vsix clean
orku: src/main.cpp src/codegen.hpp src/build.hpp $(HEADERS) build/resources.o
	$(CXX) $(CXXFLAGS) -std=c++20 -pthread -static src/main.cpp build/resources.o -Wl,-z,noexecstack $(OPENSSL_LIBS) -o $@
build/runtime.o: src/native_runtime.cpp src/native_api.hpp src/decimal.hpp src/corelib.hpp
	mkdir -p build
	$(CXX) -Os -Wall -Wextra -std=c++20 -fpie -ffreestanding -fno-stack-protector -fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-jump-tables -c $< -o $@
build/runtime.bin: build/runtime.o src/runtime.ld
	ld -T src/runtime.ld --oformat binary $< -o $@
build/resources.o: build/runtime.bin
	ld -r -b binary $< -o $@
	objcopy --rename-section .data=.rodata,alloc,load,readonly,data,contents $@
portable: build/orku-portable
build/orku-portable: src/main.cpp src/build.hpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++20 -pthread -DORKU_PORTABLE src/main.cpp -o $@
test-portable: portable
	python3 tests/portable.py build/orku-portable
selfhost: orku
	python3 tests/selfhost.py build/selfhost
test: orku
	python3 tests/run.py
	python3 tests/regression.py
	python3 tests/native.py
	python3 tests/backend.py
	python3 tests/repl.py
	python3 tests/toolkit.py
	python3 tests/web.py
	python3 tests/databases.py
	$(CXX) -std=c++20 -Wall -Wextra tests/driver_contract.cpp -ldl -o build/driver_contract
	./build/driver_contract
	python3 tests/transport.py
	python3 tests/core_types.py
	python3 tests/devtools.py
	./orku test
	python3 tests/runtime.py
	python3 tests/bootstrap.py
	python3 tests/selfhost_lexer.py
	python3 tests/selfhost_types.py
test-wasm: orku
	python3 tests/wasm.py
test-live-db: orku
	python3 tests/live_databases.py both
test-editor: orku
	node tests/editor.js
	python3 tests/lsp.py
vsix:
	python3 editors/vscode/package.py
clean:
	rm -f orku build/selfhost/orku.cjs build/selfhost/orku-runtime.cjs build/orku-portable build/driver_contract build/orku-ng.vsix build/runtime.o build/resources.o build/runtime.bin
