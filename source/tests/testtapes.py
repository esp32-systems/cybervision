#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      testtapes.py
#       Purpose :   Load and run each tape headless, and check the screen it gets to.
#       Date :      17th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       make emulators first, with no other emulator running with -control.
#
#       testtapes.py            each tape is run (-run) until its screen is one it should
#                               get to, for up to 20 seconds. The exit code is 0 if all do.
#       testtapes.py --show     show the screens, and their checksums (for a new tape)
#
# *******************************************************************************************
# *******************************************************************************************

import os,subprocess,sys,tempfile,time,zlib

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"..",".."))
sys.path.insert(0,os.path.join(ROOT,"source","scripts"))
import control

TESTS = [                                                                       # Tape, the screen, its checksum
    ("dollarwatch.cvt","its instructions",0xF0B71BDF),
    ("escape.cvt","CHOOSE A LEVEL",0xE5ABCD40),
    ("sub-chase.cvt","the sea, the submarine at the left",0xAFA589A4),
]

def Screen(link):
    return bytes.fromhex(link.Command("SCREEN"))

def Run(tape,wanted,show):
    with tempfile.TemporaryDirectory() as storage:                              # (So no cv.cfg is used, or left.)
        emulator = subprocess.Popen([os.path.join(ROOT,"build","cybervision"),"-headless","-control","-storage",storage,
                                "-run",os.path.join(ROOT,"tapes",tape)],stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
        try:
            time.sleep(1)
            link = control.Link(control.RUNTIME_PORT)
            end = time.time() + (6 if show else 20)
            while time.time() < end:
                data = Screen(link)
                if zlib.crc32(data) == wanted:
                    return True
                time.sleep(0.1)
            if show:
                print(control.ScreenText(data,False))
                print("{0} : ${1:08X}".format(tape,zlib.crc32(data)))
            return False
        finally:
            emulator.terminate();emulator.wait()

if __name__ == "__main__":
    show = sys.argv[1:] == ["--show"]
    failed = 0
    for tape,what,wanted in TESTS:
        ok = Run(tape,-1 if show else wanted,show)
        if not show:
            print("{0} : {1} : {2}".format(tape,what,"passed" if ok else "FAILED"))
            failed += not ok
    sys.exit(1 if failed else 0)
