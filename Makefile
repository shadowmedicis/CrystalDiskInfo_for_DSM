# CrystalDiskInfo for DSM
#
# Package build (used by spksrc; also works natively):
#   make build             build the engine (bin: build/engine/cdi)
#   make install PREFIX=…  install the package files (bin/, ui/, share/) under PREFIX
#
# Development (everything runs in Docker):
#   make gen               regenerate engine/gen from the vendored upstream sources
#   make test              build the engine natively (dev image) and run the tests
#   make spk               build the SPK from the working tree with the SynoCommunity toolchain
#                          (ARCH=x64-7.2 → DS920+, ARCH=aarch64-7.2 → DS218play/DS223)
#   make spk-release       same, from the published GitHub release archive (checked by digests)
#   make screenshots       render the interface with demo data into docs/screenshots
#   make clean
VERSION  := $(shell cat $(dir $(lastword $(MAKEFILE_LIST)))VERSION)
PREFIX   ?= /usr/local/crystaldiskinfo
BUILDDIR ?= build/engine
ARCH     ?= x64-7.2
DEV_IMG  := cdi-dsm-dev
UI_IMG   := cdi-dsm-uitest

all: build

build:
	$(MAKE) -C engine BUILD=$(abspath $(BUILDDIR)) VERSION=$(VERSION)

install: build
	install -d $(PREFIX)/bin $(PREFIX)/ui/lang $(PREFIX)/ui/images $(PREFIX)/ui/texts/enu $(PREFIX)/ui/texts/fre $(PREFIX)/share/crystaldiskinfo
	install -m 755 $(BUILDDIR)/cdi $(PREFIX)/bin/cdi
	# DSM runs the web API as a CGI of the application: same program, own copy
	install -m 755 $(BUILDDIR)/cdi $(PREFIX)/ui/api.cgi
	install -m 644 ui/src/crystaldiskinfo.js ui/src/style.css $(PREFIX)/ui/
	install -m 644 engine/gen/lang/*.json $(PREFIX)/ui/lang/
	install -m 644 ui/images/*.png $(PREFIX)/ui/images/
	install -m 644 ui/texts/enu/strings $(PREFIX)/ui/texts/enu/strings
	install -m 644 ui/texts/fre/strings $(PREFIX)/ui/texts/fre/strings
	install -m 644 LICENSE $(PREFIX)/share/crystaldiskinfo/LICENSE
	install -m 644 engine/upstream/LICENSE.txt $(PREFIX)/share/crystaldiskinfo/LICENSE.CrystalDiskInfo

gen:
	python3 tools/gen_engine.py

dev-image:
	docker build -q -t $(DEV_IMG) -f docker/dev.Dockerfile docker

test: dev-image
	docker run --rm -v "$(CURDIR)":/src -w /src/engine $(DEV_IMG) \
	  sh -c 'make -j8 BUILD=/tmp/b DEV=1 && python3 tests/run_tests.py /tmp/b/cdi && sh tests/service_test.sh /tmp/b/cdi'

spk:
	tools/build_spk.sh $(ARCH) local

spk-release:
	tools/build_spk.sh $(ARCH) release

screenshots:
	docker build -q -t $(UI_IMG) -f docker/uitest.Dockerfile docker
	docker run --rm -v "$(CURDIR)":/src $(UI_IMG) sh tools/screenshots.sh /src/docs/screenshots

clean:
	rm -rf build

.PHONY: all build install gen dev-image test spk spk-release screenshots clean
