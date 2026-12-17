# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   The 1802's opcode tests (harness.c), on the PC.
#       Date :      17th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       make        build and run them : the exit status is 0 if all pass.
#
BUILD = build

test: $(BUILD)/harness
	$(BUILD)/harness

$(BUILD)/harness: harness.c ../include/cpu_execute.h ../include/cpu_module.h ../src/cpu_state.c ../src/cpu_disassemble.c
	mkdir -p $(BUILD)
	$(CC) -O2 -Wall -Werror -I../include -I../../common/include -DRUNTIME -o $@ harness.c ../src/cpu_state.c ../src/cpu_disassemble.c

clean:
	rm -rf $(BUILD)

.PHONY: test clean
