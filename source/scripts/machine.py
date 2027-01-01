#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the Cybervision in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

import time
from control import *

NAME = "the Cybervision"
GREETING = "CVCONTROL"
ROMS = "cybervision"
HAS = "try sound regs type menu"
PARTS = [("CDP1802","the CPU and the tape"),("Video","making the picture"),("Others","the sound and the keypads")]
REGISTERS = ["R{0:X}".format(i) for i in range(16)] + ["D","DF","P","X","T","IE","Q","EF"]
START_DIRECTORY = "/software/cybervision"
TYPING = None

#
#       The screen as text : a cell is one of Unicode's 2 x 3 "sextant" block characters.
#
def Sextant(pattern):
    bits = [(0x10,1),(0x20,2),(0x04,4),(0x08,8),(0x01,16),(0x02,32)]           # The cell's bits : Unicode's order
    v = sum(u for b,u in bits if pattern & b)
    if v == 0: return " "
    if v == 21: return "\u258C"                                                 # Left half
    if v == 42: return "\u2590"                                                 # Right half
    if v == 63: return "\u2588"                                                 # Full
    return chr(0x1FB00 + v - 1 - (v > 21) - (v > 42))

COLOURS = ["\x1b[97m","\x1b[93m","\x1b[92m","\x1b[91m"]                         # White, yellow, green, red
def ScreenText(data,colour):
    lines = []
    for y in range(32):
        line,last = "",-1
        for x in range(64):
            b = data[y * 64 + x]
            if colour and (b & 0x3F) and b >> 6 != last:
                line += COLOURS[b >> 6];last = b >> 6
            line += Sextant(b & 0x3F)
        lines.append(line.rstrip() + ("\x1b[0m" if colour else ""))
    return "\n".join(lines)

#
#       Text to type : as it is, with \n (ENT), \b (OFF), \e (CLR), and {1} {2} for the pad.
#
def TypeBytes(text):
    out,pad,i = bytearray(),0,0
    while i < len(text):
        if text.startswith("{1}",i): pad = 0;i += 3;continue
        if text.startswith("{2}",i): pad = 0x80;i += 3;continue
        c = text[i]
        if c == "\\" and i + 1 < len(text):
            c = {"n":"\n","b":"\b","e":"\x1b","\\":"\\"}.get(text[i+1],text[i+1]);i += 1
        out.append(ord(c) | pad)
        i += 1
    return bytes(out)

WAITING = ["nothing","a key","a tape"]                                          # STATUS's
def WaitReady(link,timeout = 60):                                               # Until the ROM waits, with nothing left to type
    end = time.time() + timeout
    while link.Command("STATUS").split()[4:5] != ["1"]:                         # (It has fewer while it waits for its ROM.)
        if time.time() > end:
            raise ControlError("It isn't waiting for anything")
        time.sleep(0.05)

@Command("tape [name | - | rewind | fast | real]","what tape is in and where it is, or change it, wind it back, or have it load quickly or not","media",(0,1))
def Tape(link,storage,words,args):
    if words and words[0].lower() in ("rewind","fast","real"): link.Command("TAPE",words[0].upper())
    elif words and TakenOut(words[0]): link.Command("TAPE","EJECT")
    elif words: link.Command("TAPE","INSERT",Name(words[0]))
    else:
        w = link.Command("TAPE").split()
        print("{0} : byte {1} of {2}, {3:.1f}s, the motor {4}, {5}, {6} lost".format(Text(w[6]) if len(w) > 6 else "nothing",
              int(w[0],16),int(w[1],16),int(w[2],16) / 1000,
              "on" if w[3] == "1" else "off","fast" if w[4] == "1" else "real time",int(w[5],16)))

@Command("start <file>","put in a tape that is on the storage, and run it","media",(1,1))
def Start(link,storage,words,args):
    link.Command("TAPE","RUN",Name(words[0]))

@Command("status","paused or not, the frame count, and what it waits for")
def Status(link,storage,words,args):
    status = link.Command("STATUS").split() + ["0"] * 6
    print("{0}, {1} frames run{2}, waiting for {3}".format("Paused" if status[0] == "1" else "Running",int(status[2],16),
          ", {0} to run".format(int(status[1],16)) if int(status[1],16) else "",WAITING[int(status[5],16)]))

@Command("screen [-c | raw]","the picture in characters (-c : in colour ; raw : its memory)","picture",(0,1))
def Screen(link,storage,words,args):
    data = link.Command("SCREEN")
    print(data if words == ["raw"] else ScreenText(bytes.fromhex(data),words == ["-c"]))

@Command("ready","wait until the ROM waits for a key or a tape")
def ReadyCommand(link,storage,words,args):
    WaitReady(link,args.timeout)

@Command("reset [run]","reset it, which clears the memory ; run types what starts the tape",words = (0,1))
def ResetCommand(link,storage,words,args):
    link.Command("RESET",*(["1"] if words else []))
