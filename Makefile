# No host compiler, linker or assembler is invoked by the default build.
COMPILER = selfhost/compiler.ork selfhost/imports.ork selfhost/control.ork selfhost/types.ork selfhost/repl.ork selfhost/project.ork selfhost/devtools.ork selfhost/packages.ork selfhost/abi.ork selfhost/core.ork
RUNTIME = selfhost/runtime.ork selfhost/values.ork selfhost/float.ork selfhost/stdlib.ork selfhost/files.ork selfhost/codecs.ork selfhost/json.ork selfhost/tasks.ork selfhost/session.ork selfhost/http.ork selfhost/host.ork selfhost/sqlite.ork selfhost/database.ork selfhost/web.ork selfhost/transport.ork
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
	python3 tests/run.py
	python3 tests/regression.py
	python3 tests/native.py
	python3 tests/backend.py
	python3 tests/stdlib.py
	python3 tests/stdlib_native.py
	python3 tests/runtime.py
	python3 tests/repl.py
	python3 tests/core_types.py
	python3 tests/linguist.py
	python3 tests/projects.py
	python3 tests/toolkit.py
	python3 tests/devtools.py
	node tests/editor.js
	python3 tests/lsp.py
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
	rm -f orku build/stage1 build/stage2 build/seed build/compiler.ork build/runtime.ork
