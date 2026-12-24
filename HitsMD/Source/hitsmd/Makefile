HITSMD_SHARED_INCLUDE ?= ../fluke-suite/shared
HITSMD_LINK_INCLUDE ?= ../fluke-suite/grip-release/Hits
CXX ?= g++
CC ?= gcc
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra -Werror
CPPFLAGS += -Isrc -Ivendor/openxy -Ivendor/mnmd
DSP = src/hitsmd_core.cpp src/hitsmd_core.h $(wildcard vendor/mnmd/*) $(wildcard vendor/openxy/opxy/*)
.PHONY: test clean native-test benchmark opmod
test: build/test build/audit build/audit-bf524 build/audit-mac build/regression build/regression-bf524 build/regression-mac build/q31 build/q31-mac build/three-voice
	./build/test
	./build/audit
	./build/audit-bf524
	./build/audit-mac
	./build/q31
	./build/q31-mac
	./build/three-voice
	./build/regression > build/regression.txt
	grep -Fx 'REGRESSION HASH be612876e3267053' build/regression.txt
	./build/regression-bf524 > build/regression-bf524.txt
	grep -Fx 'REGRESSION HASH be612876e3267053' build/regression-bf524.txt
	./build/regression-mac > build/regression-mac.txt
	grep -Fx 'REGRESSION HASH be612876e3267053' build/regression-mac.txt
build/test: $(DSP) tests/test.cpp
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/hitsmd_core.cpp tests/test.cpp -o $@
build/audit: $(DSP) tests/audit.cpp
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DHM_AUDIT_REENTRY src/hitsmd_core.cpp tests/audit.cpp -o $@
build/audit-bf524: $(DSP) tests/audit.cpp
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DHM_AUDIT_REENTRY -DHM_TEST_BF524_MUL src/hitsmd_core.cpp tests/audit.cpp -o $@
build/audit-mac: $(DSP) tests/audit.cpp
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DHM_AUDIT_REENTRY -DHM_TEST_BF524_MAC src/hitsmd_core.cpp tests/audit.cpp -o $@
build/regression: $(DSP) tests/regression.cpp
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/hitsmd_core.cpp tests/regression.cpp -o $@
build/regression-bf524: $(DSP) tests/regression.cpp
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DHM_TEST_BF524_MUL src/hitsmd_core.cpp tests/regression.cpp -o $@
build/regression-mac: $(DSP) tests/regression.cpp
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DHM_TEST_BF524_MAC src/hitsmd_core.cpp tests/regression.cpp -o $@
build/q31-mac: vendor/openxy/opxy/q31.hpp tests/q31.cpp
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DHM_TEST_BF524_MAC tests/q31.cpp -o $@
build/q31: vendor/openxy/opxy/q31.hpp tests/q31.cpp
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DHM_TEST_BF524_MUL tests/q31.cpp -o $@
build/three-voice: $(DSP) tests/three_voice.cpp
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/hitsmd_core.cpp tests/three_voice.cpp -o $@
build/bench: $(DSP) tests/bench.cpp
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/hitsmd_core.cpp tests/bench.cpp -o $@
benchmark: build/bench
	./build/bench
native-test:
	test -f "$(OPUS_KIT)/sdk/opus_plugin.h"
	mkdir -p build
	$(CC) -O2 -Wall -Wextra -Werror -I"$(OPUS_KIT)/sdk" -I"$(HITSMD_LINK_INCLUDE)" -I"$(HITSMD_SHARED_INCLUDE)" -Isrc -c tests/native.c -o build/native.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/hitsmd_core.cpp build/native.o -o build/native
	./build/native
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DHM_TEST_BF524_MAC src/hitsmd_core.cpp build/native.o -o build/native-mac
	./build/native-mac
opmod:
	./opus/build_opmod.sh
clean:
	rm -rf build
