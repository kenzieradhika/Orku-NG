# No host compiler, linker or assembler is invoked by the default build.
COMPILER = selfhost/compiler.ork selfhost/wasm.ork selfhost/portable.ork selfhost/arm64.ork selfhost/pe.ork selfhost/macho.ork selfhost/imports.ork selfhost/control.ork selfhost/types.ork selfhost/repl.ork selfhost/project.ork selfhost/devtools.ork selfhost/packages.ork selfhost/abi.ork selfhost/core.ork
RUNTIME = selfhost/runtime.ork selfhost/wasi.ork selfhost/linux-arm64.ork selfhost/windows.ork selfhost/darwin.ork selfhost/values.ork selfhost/float.ork selfhost/stdlib.ork selfhost/files.ork selfhost/codecs.ork selfhost/json.ork selfhost/tasks.ork selfhost/session.ork selfhost/http.ork selfhost/host.ork selfhost/sqlite.ork selfhost/database.ork selfhost/web.ork selfhost/transport.ork
SEED = bootstrap/linux-x86_64.gz.b64
SEED_SHA = add93518b180e60aefe79760c23e2cc54447231af69f831d759138aa15fc0fac

.PHONY: all test test-live-db vsix clean
.DELETE_ON_ERROR:
all: orku

build:
	mkdir -p build

build/seed: $(SEED) Makefile | build
	base64 -d $< | gzip -dc > $@
	echo "$(SEED_SHA)  $@" | sha256sum -c -
	chmod 755 $@

build/compiler.ork: $(COMPILER) Makefile | build
	cat $(COMPILER) > $@

build/runtime.ork: $(RUNTIME) Makefile | build
	cat $(RUNTIME) > $@

build/stage1: build/seed build/compiler.ork build/runtime.ork
	rm -f $@
	PATH= ./build/seed bootstrap build/compiler.ork build/runtime.ork $@

build/stage2: build/stage1 build/compiler.ork build/runtime.ork
	rm -f $@
	PATH= ./build/stage1 bootstrap build/compiler.ork build/runtime.ork $@
	cmp build/stage1 build/stage2

orku: build/stage2
	install -m 755 $< $@

test: orku
	python3 tests/diagnostics.py
	python3 tests/selfhost.py
	python3 tests/frontend.py
	python3 tests/run.py
	python3 tests/regression.py
	python3 tests/native.py
	python3 tests/backend.py
	python3 tests/stdlib.py
	python3 tests/stdlib_native.py
	python3 tests/runtime.py
	python3 tests/repl.py
	python3 tests/stability.py
	python3 tests/lifetime.py
	python3 tests/core_types.py
	python3 tests/linguist.py
	python3 tests/projects.py
	python3 tests/toolkit.py
	python3 tests/devtools.py
	python3 tests/web.py
	python3 tests/transport.py
	ORKU_STANDALONE=1 python3 tests/web.py
	ORKU_STANDALONE=1 python3 tests/transport.py
	python3 tests/databases.py
	./orku test

test-live-db: orku
	python3 tests/live_databases.py both

vsix:
	python3 editors/vscode/package.py

clean:
	rm -f build/orku.wasm build/orku-arm64 build/orku.exe build/orku-macos-arm64 build/orku-macos-x64 build/orku-android-x64
	rm -f orku build/stage1 build/stage2 build/seed build/compiler.ork build/runtime.ork

.PHONY: portable test-wasm test-portable test-editor
portable: build/orku.wasm build/orku-arm64 build/orku.exe build/orku-macos-arm64 build/orku-macos-x64 build/orku-android-x64

build/orku.wasm: TARGET = wasm
build/orku-arm64: TARGET = arm64
build/orku.exe: TARGET = windows-x64
build/orku-macos-arm64: TARGET = macos-arm64
build/orku-macos-x64: TARGET = macos-x64
build/orku-android-x64: TARGET = android-x64
build/orku.wasm build/orku-arm64 build/orku.exe build/orku-macos-arm64 build/orku-macos-x64 build/orku-android-x64: orku
	rm -f $@
	PATH= ./orku bootstrap build/compiler.ork build/runtime.ork $@ --target $(TARGET)

test-wasm: orku
	python3 tests/wasm.py
	python3 tests/wasm_parity.py

test-portable: portable
	python3 tests/portable.py
	python3 tests/platform_cli.py build/orku-android-x64 android-x64
	python3 tests/stability.py build/orku-android-x64

test-editor: orku
	node tests/editor.js
	python3 tests/lsp.py

build/order.wasm: orku examples/order.ork
	cp examples/order.ork build/demo.ork
	cd build && PATH= ../orku build --target wasm demo.ork -o order.wasm

portable: build/order.wasm
