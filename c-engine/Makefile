# BUILD-CHECK DSA engine — Linux build (see README.md in this directory).
#
#   make            build build/libbuildcheck_dsa.so
#   make test       build and run the C unit tests
#   make clean
#
# The Windows build (buildcheck_dsa.dll) is separate: use build.ps1 with
# MSYS2 UCRT64 GCC. The two binaries are not interchangeable.

CC      ?= cc
CFLAGS  ?= -O2 -g -Wall -Wextra -Werror -std=c11 -Iinclude
HEADERS := include/buildcheck_dsa.h
SOURCES := src/component_list.c src/component_stack.c

all: build/libbuildcheck_dsa.so

build/libbuildcheck_dsa.so: $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -fPIC -shared $(SOURCES) -o $@ -lm

build/test_dsa: tests/test_dsa.c build/libbuildcheck_dsa.so $(HEADERS)
	$(CC) $(CFLAGS) -DBC_USING_DLL tests/test_dsa.c -Lbuild -lbuildcheck_dsa -o $@ -lm

test: build/test_dsa
	LD_LIBRARY_PATH=build ./build/test_dsa

clean:
	rm -rf build

.PHONY: all test clean
