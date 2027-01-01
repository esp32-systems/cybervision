#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      runtests.py
#       Purpose :   Loads and runs each tape, and tries the menu and control.py.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 runtests.py [name ...]      all of them, or those named
#
#       tapes       each tape, fast, to the screen it should get to
#       real        Escape again, but in real time : the same screen, and no byte of the tape lost
#       control     control.py's commands, the menu and the settings
#
#       "make emulator" first. The tapes are in disks/ (documents/roms.md). They run flat out, but for the last, with no window
#       and no sound. A screen is known by the checksum of its memory. These are what the emulator before this one, of
#       17th December 2026, had, which was compared with a video of a real one.
#

import os, shutil, socket, subprocess, sys, tempfile, time, zlib

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "source", "scripts"))

PROGRAM = os.path.join(ROOT, "build", "cybervision")
DISKS = os.path.join(ROOT, "disks")
QUIET = dict(os.environ, SDL_VIDEODRIVER = "dummy", SDL_AUDIODRIVER = "dummy")
TAPES = [                                                                       # Its frames, its screen, and that's checksum
    ("dollarwatch.cvt", 3000, "its instructions", 0xF0B71BDF),
    ("escape.cvt", 3000, "CHOOSE A LEVEL", 0xE5ABCD40),
    ("sub-chase.cvt", 3000, "the sea, with the submarine at the left", 0xAFA589A4),
]
failed = 0

def Check(what, right, seen = ""):
    global failed
    print("{0:<62} : {1}".format(what, "right" if right else "WRONG " + str(seen)))
    failed += not right

def Screen(dump):
    return open(dump, "rb").read()[0x800:0x1000]

def RunTape(name, frames, *options):
    with tempfile.TemporaryDirectory() as tmp:
        shutil.copy(os.path.join(DISKS, name), tmp)
        dump = os.path.join(tmp, "dump")
        out = subprocess.run([PROGRAM, "-storage", tmp, "-headless", "-speed", "0", "-frames", str(frames), "-run", name,
                              "-dump", dump, *options], env = QUIET, capture_output = True, text = True, timeout = 100)
        return Screen(dump), out.stdout + out.stderr

def Tapes():
    for name, frames, what, wanted in TAPES:
        crc = zlib.crc32(RunTape(name, frames)[0])
        Check("{0} : {1}".format(name, what), crc == wanted, "{0:08X}".format(crc))

def Real():
    screen, log = RunTape("escape.cvt", 60 * 60 * 4, "-deck", "real")
    Check("Escape in real time, to the same screen", zlib.crc32(screen) == TAPES[1][3], "{0:08X}".format(zlib.crc32(screen)))
    Check("No byte of it lost", "not read in time" not in log)

def FreePort():
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port

def Control():
    port = str(FreePort())
    with tempfile.TemporaryDirectory() as tmp:
        shutil.copy(os.path.join(DISKS, "escape.cvt"), tmp)
        emulator = subprocess.Popen([PROGRAM, "-storage", tmp, "-headless", "-control", port], env = QUIET,
                                    stdout = subprocess.DEVNULL, stderr = subprocess.DEVNULL)
        def Do(*words):
            r = subprocess.run([sys.executable, os.path.join(ROOT, "source/scripts/control.py"), "--port", "tcp:localhost:" + port, *words],
                               capture_output = True, text = True, timeout = 60)
            return r.stdout + r.stderr
        try:
            time.sleep(0.7)
            Check("It waits for a tape", "for a tape" in Do("ready") + Do("status"), Do("status"))
            Do("start", "escape.cvt")
            end = time.time() + 20
            while time.time() < end and zlib.crc32(bytes.fromhex(Do("screen", "raw").strip())) != TAPES[1][3]:
                time.sleep(0.2)
            Check("start, to CHOOSE A LEVEL", time.time() < end)
            Do("poke", "300", "12", "34")
            Check("poke, and peek", "12 34" in Do("peek", "300", "2"), Do("peek", "300", "2"))
            Do("key", "ctrl+f11")
            menu = Do("menu")
            Check("Ctrl-F11 opens the menu", "Cybervision 2001" in menu and "escape.cvt" in menu, menu)
            Do("key", "down", "down", "down", "down", "down", "return")
            Do("key", "left", "return", "ctrl+f11")                                # Its speed : real time. Shut
            Check("and shuts it", "shut" in Do("menu"), Do("menu"))
            cfg = os.path.join(tmp, "cybervision.cfg")
            text = open(cfg).read() if os.path.exists(cfg) else ""
            Check("The settings are kept", "tape" in text and "escape.cvt" in text, text)
            Do("key", "ctrl+f11", "down", "down", "down", "return")
            menu = Do("menu")
            Check("Put in a tape, and run it, lists the tapes", "and run it" in menu and "escape.cvt" in menu, menu)
            Do("key", "esc", "esc")
            Do("reset")
            Do("pause")
            Do("run", "50")
            Check("pause, and run", "Paused" in Do("status"), Do("status"))
        finally:
            emulator.terminate()
            emulator.wait()

TESTS = { "tapes":Tapes, "real":Real, "control":Control }

for name in sys.argv[1:] or TESTS:
    TESTS[name]()
print("{0} failed".format(failed))
sys.exit(1 if failed else 0)
