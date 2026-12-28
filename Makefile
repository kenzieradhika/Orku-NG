# No host compiler, linker or assembler is invoked by the default build.
COMPILER = selfhost/compiler.ork selfhost/core.ork
RUNTIME = selfhost/runtime.ork selfhost/values.ork selfhost/float.ork
SEED = bootstrap/linux-x86_64.gz.b64
SEED_SHA = add93518b180e60aefe79760c23e2cc54447231af69f831d759138aa15fc0fac

.PHONY: all test clean reference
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
	python3 tests/selfhost.py
	python3 tests/diagnostics.py
	python3 tests/run.py
	python3 tests/regression.py
	python3 tests/native.py
	python3 tests/backend.py

# Optional alpha.3 oracle for migration tests only.
reference:
	$(MAKE) -f bootstrap/reference.mk build/reference

clean:
	rm -f orku build/stage1 build/stage2 build/seed build/compiler.ork build/runtime.ork

# Keep the experimental C++ tree isolated from the self-hosted compiler.
.PHONY: preview test-preview
preview test-preview: | build
	mkdir -p build/preview
	cp -R $(wildcard src tests docs examples tools editors benchmarks LICENSES .gitattributes) build/preview/
	mkdir -p build/preview/bootstrap
	if test -f bootstrap/seed.ork; then cp bootstrap/seed.* build/preview/bootstrap/; fi
	if test -d bootstrap/preview-tests; then cp bootstrap/preview-tests/*.py build/preview/tests/; fi
	cp bootstrap/preview.mk build/preview/Makefile
	cp docs/Preview.md build/preview/README.md
	$(MAKE) -C build/preview $(if $(filter test-preview,$@),test,orku)
