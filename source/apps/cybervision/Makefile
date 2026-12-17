include ../../environment/system.make
APPNAME = cybervision
CPU_DEBUGGER = 1                                                                # The 1802 debugger, on F10
#
#       The ROM (roms/cybervision2001.bin, committed) is built in, as a C array, by bin2c.py.
#       The machine uses it from step 3 of the plan.
#
ROMSOURCES = $(CURDIR)/cybervision_rom.c
RUNDEPS = $(ROMSOURCES)
include $(BUILDENVDIR)board.make

$(CURDIR)/cybervision_rom.c: $(ROOTDIR)../roms/cybervision2001.bin $(ROOTDIR)scripts/bin2c.py
	$(PYTHON) $(ROOTDIR)scripts/bin2c.py $< $@ cybervisionRom

prepare: $(ROMSOURCES)
emulator: $(ROMSOURCES)
