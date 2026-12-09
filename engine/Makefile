# Engine build. Native by default; cross-compiles when CXX/CXXFLAGS/LDFLAGS come from spksrc.
CXX      ?= g++
BUILD    ?= build
VERSION  ?= $(shell cat ../VERSION 2>/dev/null || echo 0.0.0)
CXXFLAGS ?= -O2
CXXFLAGS += -std=c++17 -Wall -Wextra -Wno-unused-variable -Icompat -Igen -Isrc -DCDI_PACKAGE_VERSION=\"$(VERSION)\"
# upstream sources are compiled as they are: their warnings are not ours to fix
GENFLAGS  = -w
# DEV=1 adds the test hooks of the web API (never set for the package)
ifeq ($(DEV),1)
CXXFLAGS += -DCDI_DEV
endif
LDFLAGS  += -static-libstdc++ -static-libgcc

SRC = src/main.cpp src/scan.cpp src/ata_glue.cpp src/linux_disk.cpp src/fixture.cpp \
      src/settings.cpp src/daemon.cpp src/cgi.cpp
GEN = gen/AtaSmartPortable.cpp gen/NVMeInterpreter.cpp
OBJ = $(SRC:%.cpp=$(BUILD)/%.o) $(GEN:%.cpp=$(BUILD)/%.o)

all: $(BUILD)/cdi

$(BUILD)/cdi: $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJ) $(LDFLAGS)

$(BUILD)/gen/%.o: gen/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(GENFLAGS) -c $< -o $@

$(BUILD)/src/%.o: src/%.cpp $(wildcard src/*.h) compat/win_compat.h
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: $(BUILD)/cdi
	python3 tests/run_tests.py $(BUILD)/cdi

clean:
	rm -rf $(BUILD)

.PHONY: all test clean
