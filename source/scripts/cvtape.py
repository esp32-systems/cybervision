#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      cvtape.py
#       Purpose :   Cybervision tapes : .wav recordings to .cvt byte tapes, and back.
#       Date :      17th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       cvtape.py decode <tape.wav> [tape.cvt]  [--channel left|right] [--set key=value ...]
#       cvtape.py list <tape.cvt>               the header, the blocks, what the ROM loads
#       cvtape.py wav <tape.cvt> [tape.wav]     a recording a real Cybervision can load
#       cvtape.py set <tape.cvt> key=value ...  change header lines (key= removes one)
#       cvtape.py mend <tape.cvt> <bad> <good>  a block spoilt by dropouts : its program
#                                               from the sync on replaced by the good copy's
#                                               (blocks by their time, in seconds)
#
#       The format is in documents/tapeformat.md. In short : each bit is 508us, a 0 two
#       cycles of 3934Hz, a 1 one cycle of 1967Hz ; the line rests at 0 ; a byte is a 1
#       (the start bit), its 8 bits highest first, then a 0. The data is on the right channel
#       of a stereo recording (the voice on the left), or the only one.
#
#       Needs numpy.
#
# *******************************************************************************************
# *******************************************************************************************

import difflib,os,struct,sys,wave
import numpy as np

BIT_US = 1e6 / 1967                                                             # A bit : 508us
SHORT_MAX_US = 190                                                              # Half cycles : short (3934Hz,
LONG_MAX_US = 400                                                               # 127us) or long (1967Hz, 254us)
GAP_MS = 20                                                                     # Bytes further apart : a new block
MAGIC = b"CVT\x1a"

# *******************************************************************************************
#
#                                   Reading a recording
#
# *******************************************************************************************

def ReadWav(name,channel):
    """The data channel as floats, and the sample rate."""
    w = wave.open(name)
    channels,width,rate,frames = w.getnchannels(),w.getsampwidth(),w.getframerate(),w.getnframes()
    raw = w.readframes(frames)
    if width == 1:
        data = np.frombuffer(raw,dtype = np.uint8).astype(np.float32) - 128
    elif width == 2:
        data = np.frombuffer(raw,dtype = "<i2").astype(np.float32)
    else:
        raise ValueError("{0} : {1}-bit samples are not handled".format(name,width * 8))
    data = data.reshape(-1,channels)
    if channels == 1:
        return data[:,0],rate
    return data[:,0 if channel == "left" else 1],rate

def HalfCycles(x,rate):
    """The times (us) of the signal's crossings, by a Schmitt trigger whose threshold follows
       the signal : 30% of its peak over the last and next millisecond or so, so a dropout
       (the tape's level falling to a fifth) is still read, but never under 6% of the whole
       recording's level, so the noise between the data is not."""
    x = x - np.mean(x)
    level = np.percentile(np.abs(x),99)
    block = max(1,int(rate / 2000))                                             # Half a millisecond
    n = len(x) // block * block
    peaks = np.abs(x[:n]).reshape(-1,block).max(axis = 1)
    peaks = np.maximum.reduce([np.roll(peaks,k) for k in (-2,-1,0,1,2)])         # Over about 2.5ms
    envelope = np.repeat(peaks,block)
    envelope = np.concatenate((envelope,np.full(len(x) - n,envelope[-1] if n else level)))
    threshold = np.maximum(envelope * 0.3,level * 0.06)
    high,low = x > threshold,x < -threshold
    idx = np.nonzero(high | low)[0]
    side = high[idx]
    change = np.nonzero(side[1:] != side[:-1])[0] + 1                           # From one side to the other
    return idx[change] * (1e6 / rate)

def Bits(times):
    """The bits, each with its time (us) : two short half cycles x 2 is a 0, two long a 1.
       A half cycle that fits neither ends the run (None)."""
    lengths = np.diff(times)
    bits = []
    i = 0
    n = len(lengths)
    while i < n:
        v = lengths[i]
        if v <= SHORT_MAX_US:                                                   # Short : a 0 is four of them
            if i + 3 < n and all(lengths[i + k] <= SHORT_MAX_US for k in range(4)):
                bits.append((0,times[i + 4]));i += 4;continue
        elif v <= LONG_MAX_US:                                                  # Long : a 1 is two
            if i + 1 < n and SHORT_MAX_US < lengths[i + 1] <= LONG_MAX_US:
                bits.append((1,times[i + 2]));i += 2;continue
        bits.append((None,times[i + 1]))
        i += 1
    return bits

def Bytes(bits):
    """The bytes, each with the time (us) it ends : a start bit 1, 8 bits highest first,
       a stop bit 0. Returns them and the count of frames with a bad stop bit."""
    out,bad = [],0
    i = 0
    while i + 10 <= len(bits):
        if bits[i][0] == 1:
            frame = [b for b,t in bits[i + 1:i + 10]]
            if None not in frame:
                value = 0
                for b in frame[:8]:
                    value = (value << 1) | b
                if frame[8] != 0:
                    bad += 1
                out.append((value,bits[i + 9][1]))
                i += 10
                continue
        i += 1
    return out,bad

def Blocks(data):
    """Bytes into blocks : a gap of more than GAP_MS between bytes starts a new one. Each
       block is (time in ms of its first byte, bytes)."""
    blocks = []
    last = None
    for value,t in data:
        if last is None or t - last > GAP_MS * 1000 + BIT_US * 10:
            blocks.append([int((t - BIT_US * 10) / 1000),bytearray()])
        blocks[-1][1].append(value)
        last = t
    return [(t,bytes(b)) for t,b in blocks]

# *******************************************************************************************
#
#                                       .cvt files
#
# *******************************************************************************************

def WriteCvt(name,header,blocks):
    text = "".join("{0}: {1}\n".format(k,v) for k,v in header.items()).encode("utf-8")
    out = bytearray(MAGIC) + struct.pack("<H",len(text)) + text
    for t,b in blocks:
        out += struct.pack("<IH",t,len(b)) + b
    open(name,"wb").write(out)

def ReadCvt(name):
    data = open(name,"rb").read()
    if data[:4] != MAGIC:
        raise ValueError(name + " : not a .cvt")
    n = struct.unpack("<H",data[4:6])[0]
    header = {}
    for line in data[6:6 + n].decode("utf-8").splitlines():
        if ":" in line:
            k,v = line.split(":",1)
            header[k.strip()] = v.strip()
    blocks,p = [],6 + n
    while p < len(data):
        t,length = struct.unpack("<IH",data[p:p + 6])
        blocks.append((t,data[p + 6:p + 6 + length]))
        p += 6 + length
    return header,blocks

# *******************************************************************************************
#
#                               What the ROM's loader does with it
#
# *******************************************************************************************

def RomLoad(blocks):
    """The ROM's loader (documents/reference/rom.asm) run over the tape's bytes : the programs it loads
       (start, end, bytes), where it stops, and any complaint."""
    stream = b"".join(b for t,b in blocks)
    p,programs = 0,[]
    def sync():                                                                 # Up to 255 bytes, then $A5 $A5
        nonlocal p
        count = 0
        while p < len(stream):
            byte = stream[p];p += 1;count += 1
            if byte == 0xA5 and p < len(stream):
                second = stream[p];p += 1;count += 1
                if second == 0xA5:
                    return True
            if count >= 255:
                return False
        return False
    if not sync():
        return programs,p,"no sync : the ROM shows CHECK THE TAPE"
    p += 1                                                                      # The spare byte
    while True:
        if p + 5 > len(stream):
            return programs,p,"the tape ends in a header"
        start,end,more = (stream[p] << 8) | stream[p + 1],(stream[p + 2] << 8) | stream[p + 3],stream[p + 4]
        p += 5
        length = ((end - start) & 0xFFFF) + 1
        if p + length > len(stream):
            return programs,p,"the tape ends in ${0:04X}-${1:04X}'s data".format(start,end)
        programs.append((start,end,stream[p:p + length]))
        p += length
        if more == 0:
            return programs,p,None
        if not sync():
            return programs,p,"no sync for the next program"
        p += 1

# *******************************************************************************************
#
#                                       Writing a recording
#
# *******************************************************************************************

def ToWav(name,blocks,rate = 44100,voice = None):
    """A stereo recording : the data on the right, silence (or the voice) on the left."""
    def cycle(freq,count):
        n = int(round(rate / freq))
        t = np.arange(n * count)
        return np.sin(2 * np.pi * t / n) * 12000
    zero,one = cycle(3934,2),cycle(1967,1)
    parts,now = [],0
    for t,b in blocks:
        gap = int(t * rate / 1000) - now                                        # Idle (0 bits) until the block
        if gap > 0:
            count = max(1,int(gap / len(zero)))
            parts.append(np.tile(zero,count));now += len(zero) * count
        for byte in b:
            bits = [1] + [(byte >> (7 - k)) & 1 for k in range(8)] + [0]
            for bit in bits:
                parts.append(one if bit else zero);now += len(zero)
    parts.append(np.tile(zero,20))
    right = np.concatenate(parts).astype("<i2")
    left = np.zeros_like(right)
    w = wave.open(name,"wb")
    w.setnchannels(2);w.setsampwidth(2);w.setframerate(rate)
    w.writeframes(np.column_stack((left,right)).tobytes())
    w.close()

# *******************************************************************************************
#
#                                           Commands
#
# *******************************************************************************************

def Decode(wavName,cvtName,channel,settings):
    x,rate = ReadWav(wavName,channel)
    times = HalfCycles(x,rate)
    bits = Bits(times)
    data,bad = Bytes(bits)
    blocks = Blocks(data)
    header = { "title":os.path.splitext(os.path.basename(wavName))[0],
               "source":os.path.basename(wavName),
               "length":"{0:.1f}s".format(len(x) / rate) }
    if channel == "right":
        header["voice"] = os.path.basename(wavName)
    header.update(settings)
    WriteCvt(cvtName,header,blocks)
    print("{0} : {1} bytes in {2} blocks, {3} with a bad stop bit".format(cvtName,len(data),len(blocks),bad))
    return blocks

def List(name):
    header,blocks = ReadCvt(name)
    for k,v in header.items():
        print("{0}: {1}".format(k,v))
    print()
    for t,b in blocks:
        print("  {0:>8.3f}s  {1:>6} bytes  {2}{3}".format(t / 1000,len(b)," ".join("{0:02X}".format(x) for x in b[:12])," ..." if len(b) > 12 else ""))
    programs,p,error = RomLoad(blocks)
    total = sum(len(b) for t,b in blocks)
    print()
    for start,end,data in programs:
        print("  The ROM loads ${0:04X}-${1:04X} ({2} bytes)".format(start,end,len(data)))
    print("  It runs $0500" if programs and error is None else "  " + (error or ""))
    print("  {0} of the tape's {1} bytes are read by the ROM ; the rest by the program".format(p,total))

def Set(name,settings):
    header,blocks = ReadCvt(name)
    for k,v in settings.items():
        if v == "": header.pop(k,None)
        else: header[k] = v
    WriteCvt(name,header,blocks)

def FindBlock(blocks,seconds):
    """The index of the block starting nearest the time (seconds)."""
    return min(range(len(blocks)),key = lambda i:abs(blocks[i][0] / 1000 - seconds))

def Mend(name,bad,good):
    """Replace a damaged block's program (from its A5 A5 on) with a good copy's, checking
       that all but 4 at most of the bytes left in the damaged one are in the good one, in
       order (a dropout loses bytes, or spoils one)."""
    header,blocks = ReadCvt(name)
    b,g = FindBlock(blocks,bad),FindBlock(blocks,good)
    tb,badData = blocks[b]
    tg,goodData = blocks[g]
    sb,sg = badData.find(b"\xA5\xA5"),goodData.find(b"\xA5\xA5")
    if sb < 0 or sg < 0:
        raise ValueError("no sync in one of the blocks")
    matcher = difflib.SequenceMatcher(None,badData[sb:],goodData[sg:],autojunk = False)
    same = sum(m.size for m in matcher.get_matching_blocks())
    if len(badData) - sb - same > 4:                                            # More than a few bytes wrong
        raise ValueError("the blocks at {0:.1f}s and {1:.1f}s are not the same program".format(tb / 1000,tg / 1000))
    blocks[b] = (tb,badData[:sb] + goodData[sg:])
    note = "the block at {0:.1f}s mended from the copy at {1:.1f}s ({2} bytes lost, {3} spoilt)".format(tb / 1000,tg / 1000,len(goodData) - sg - (len(badData) - sb),len(badData) - sb - same)
    header["mended"] = (header["mended"] + " ; " + note) if "mended" in header else note
    WriteCvt(name,header,blocks)
    print(name,":",note)

def Settings(words):
    out = {}
    for w in words:
        if "=" not in w:
            raise ValueError("{0} : key=value".format(w))
        k,v = w.split("=",1)
        out[k.strip()] = v.strip()
    return out

def Main(argv):
    if len(argv) < 2 or argv[0] not in ("decode","list","wav","set","mend"):
        print(__doc__ if __doc__ else "",end = "")
        print("cvtape.py decode <tape.wav> [tape.cvt] [--channel left|right] [--set key=value ...]")
        print("cvtape.py list <tape.cvt>")
        print("cvtape.py wav <tape.cvt> [tape.wav]")
        print("cvtape.py set <tape.cvt> key=value ...")
        print("cvtape.py mend <tape.cvt> <bad seconds> <good seconds>")
        return 1
    command,args = argv[0],argv[1:]
    if command == "decode":
        channel,settings,names = None,{},[]
        i = 0
        while i < len(args):
            if args[i] == "--channel": channel = args[i + 1];i += 2
            elif args[i] == "--set":
                i += 1
                while i < len(args) and not args[i].startswith("--"):
                    settings.update(Settings([args[i]]));i += 1
            else: names.append(args[i]);i += 1
        w = wave.open(names[0])
        if channel is None:
            channel = "right" if w.getnchannels() == 2 else "left"
        cvt = names[1] if len(names) > 1 else os.path.splitext(names[0])[0] + ".cvt"
        Decode(names[0],cvt,channel,settings)
    elif command == "list":
        List(args[0])
    elif command == "wav":
        header,blocks = ReadCvt(args[0])
        out = args[1] if len(args) > 1 else os.path.splitext(args[0])[0] + "_out.wav"
        ToWav(out,blocks)
        print(out)
    elif command == "mend":
        Mend(args[0],float(args[1]),float(args[2]))
    elif command == "set":
        Set(args[0],Settings(args[1:]))
    return 0

if __name__ == "__main__":
    sys.exit(Main(sys.argv[1:]))
