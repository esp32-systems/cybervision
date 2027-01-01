# *******************************************************************************************
#
#       The CDP1802 emulation, checked on the PC. Needs gcc.
#
#       make        : runs the checks, printing each failure (20 at most) and a total.
#
# *******************************************************************************************

CPU = ..

all: build/tests build/opcodes
	./build/tests
	./build/opcodes

build/%: %.c $(CPU)/src/cpu1802.c $(CPU)/include/cpu_execute.h $(CPU)/include/cpu1802_module.h
	mkdir -p build
	gcc -O2 -Wall -Werror -DRUNTIME -I../../../shared/systems/common/include -I$(CPU)/include $< $(CPU)/src/cpu1802.c -o $@

clean:
	rm -rf build

.PHONY: all clean
