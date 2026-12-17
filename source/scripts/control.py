#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      control.py
#       Purpose :   Control the Cybervision emulator (on the board, or the runtime) from the PC.
#       Date :      13th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       It talks to the control part (components/control) over the board's USB-C port, or the
#       runtime's TCP port (make run ARGS=-control). The board's log is off while it does.
#
#       Files on the storage (SD card) can be listed, copied, renamed and deleted, the
#       display saved, keys pressed, and the Cybervision paused and resumed ; keys typed on
#       its keypads, its screen shown as text, its registers and memory read and written, and
#       it reset ; the tape put in the deck and wound, and the sound recorded.
#
#       Run with no arguments, or -h, for the commands. Needs pyserial for the board.
#
# *******************************************************************************************
# *******************************************************************************************

import argparse,os,re,socket,sys,time
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))

DEFAULT_PORT = "COM3" if os.name == "nt" else "/dev/ttyACM0"
RUNTIME_PORT = "tcp:localhost:6565"
CHUNK = 4096                                                                    # Bytes a command carries

class ControlError(Exception):
    pass

# *******************************************************************************************
#
#                               The link to the board or runtime
#
# *******************************************************************************************

class Link:
    def __init__(self,port,verbose = False):
        self.verbose = verbose
        self.buffer = b""
        if port.startswith("tcp:"):
            host,number = port[4:].rsplit(":",1)
            try:
                self.socket = socket.create_connection((host,int(number)),timeout = 5)
            except OSError as e:
                raise ControlError("Can't connect to {0} : is the runtime running with -control ? ({1})".format(port,e))
            self.socket.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
            self.serial = None
        else:
            try:
                import serial
            except ImportError:
                raise ControlError("pyserial is needed for the board : pip install pyserial")
            try:
                self.serial = serial.Serial(port,115200,timeout = 0.1)
            except serial.SerialException as e:
                raise ControlError("Can't open {0} ({1})".format(port,e))
            self.socket = None
        self._Start()

    def _Send(self,data):
        if self.socket is not None:
            self.socket.sendall(data)
        else:
            self.serial.write(data)

    def _Receive(self):
        if self.socket is not None:
            self.socket.settimeout(0.1)
            try:
                data = self.socket.recv(65536)
                if data == b"":
                    raise ControlError("The connection was closed")
                return data
            except socket.timeout:
                return b""
        return self.serial.read(max(1,self.serial.in_waiting))

    def _ReadLine(self,timeout):
        end = time.time() + timeout
        while b"\n" not in self.buffer:
            if time.time() > end:
                raise ControlError("No reply")
            self.buffer += self._Receive()
        line,self.buffer = self.buffer.split(b"\n",1)
        return line.decode("latin-1").strip()

    #
    #       Start : HELLO, until it is answered, skipping any log text before it.
    #
    def _Start(self):
        for attempt in range(5):
            self._Send(b"\nHELLO\n")
            end = time.time() + 2
            while time.time() < end:
                try:
                    line = self._ReadLine(end - time.time())
                except ControlError:
                    break
                if line.startswith("OK CVCONTROL"):
                    time.sleep(0.05)                                            # Anything after it : discard.
                    self.buffer = b""
                    self._Receive()
                    return
        raise ControlError("The Cybervision does not answer : is the emulator running ?")

    #
    #       Send a command, return the reply after OK (or raise its error).
    #
    def Command(self,*words,timeout = 10):
        text = " ".join(str(w) for w in words)
        if self.verbose:
            print(">",text[:100],file = sys.stderr)
        self._Send(text.encode("latin-1") + b"\n")
        reply = self._ReadLine(timeout)
        if self.verbose:
            print("<",reply[:100],file = sys.stderr)
        if reply.startswith("ERR"):
            raise ControlError("{0} : {1}".format(words[0],reply[4:]))
        if not reply.startswith("OK"):
            raise ControlError("{0} : strange reply {1}".format(words[0],reply[:40]))
        return reply[3:]

    def Close(self):
        try:
            self.Command("BYE",timeout = 2)
        except Exception:
            pass
        if self.socket is not None:
            self.socket.close()
        else:
            self.serial.close()

def Hex(data):
    return data.hex().upper() if len(data) > 0 else ""

def Name(name):
    return Hex(name.encode("latin-1"))

# *******************************************************************************************
#
#                                   Files on the storage
#
# *******************************************************************************************

class Storage:
    def __init__(self,link):
        self.link = link

    def List(self,directory = "/"):
        reply = self.link.Command("DIR",Name(directory) or "2F")
        entries = []
        for item in reply.split(",") if reply != "" else []:
            kind,size,name = item.split(":",2)
            name = bytes.fromhex(name).decode("latin-1")
            if name not in (".",".."):
                entries.append((name,kind == "D",int(size,16)))
        return sorted(entries,key = lambda e: (not e[1],e[0].lower()))

    def Read(self,name,offset,count):
        return bytes.fromhex(self.link.Command("READ",Name(name),"{0:X}".format(offset),"{0:X}".format(count)))

    def ReadAll(self,name,progress = None):
        data = b""
        while True:
            part = self.Read(name,len(data),CHUNK)
            data += part
            if progress:
                progress(len(data))
            if len(part) < CHUNK:
                return data

    def Write(self,name,offset,data):
        self.link.Command("WRITE",Name(name),"{0:X}".format(offset),Hex(data))

    def WriteAll(self,name,data,progress = None):
        self.link.Command("CREATE",Name(name))
        for offset in range(0,len(data),CHUNK):
            self.Write(name,offset,data[offset:offset+CHUNK])
            if progress:
                progress(offset + len(data[offset:offset+CHUNK]))

    def Delete(self,name):
        self.link.Command("DELETE",Name(name))

    def Rename(self,old,new):
        self.link.Command("RENAME",Name(old),Name(new))

    def MakeDirectory(self,name):
        self.link.Command("MKDIR",Name(name))

    def Exists(self,name):
        directory,_,leaf = name.rstrip("/").rpartition("/")
        return any(e[0] == leaf for e in self.List(directory or "/"))

# *******************************************************************************************
#
#                                   Keys
#
# *******************************************************************************************

#
#       Keys of the keyboard itself, by USB code : the emulator's own, and its menus'.
#
KEYBOARD_KEYS = {
    "enter":0x28,"esc":0x29,"tab":0x2B,"space":0x2C,"pageup":0x4B,"delete":0x4C,"pagedown":0x4E,
    "right":0x4F,"left":0x50,"down":0x51,"up":0x52
}
KEYBOARD_KEYS.update({"f{0}".format(n):0x39 + n for n in range(1,13)})
KEYBOARD_KEYS.update({chr(ord("a") + n):0x04 + n for n in range(26)})
KEYBOARD_KEYS.update({"1234567890"[n]:0x1E + n for n in range(10)})

KEY_TIME = 0.12                                                                 # A press is 60ms, then up as long.

# *******************************************************************************************
#
#                                           Commands
#
# *******************************************************************************************

def Progress(name,total):
    if total < CHUNK * 4 or not sys.stderr.isatty():
        return None
    def show(done):
        print("\r{0} : {1}%".format(name,done * 100 // max(1,total)),end = "",file = sys.stderr)
        if done >= total:
            print(file = sys.stderr)
    return show

class Controller:
    def __init__(self,link):
        self.link = link
        self.storage = Storage(link)

    def Status(self):                                                           # paused, typing, ready
        return [w == "1" for w in self.link.Command("STATUS").split()]

    def Wait(self,timeout = 30):                                                # Until the ROM waits, nothing typed
        end = time.time() + timeout
        while time.time() < end:
            if self.Status()[2]:
                return True
            time.sleep(0.1)
        return False

    def Press(self,keys):                                                       # Keys of the keyboard, in turn
        for key in keys:
            if key.lower() not in KEYBOARD_KEYS:
                raise ControlError("No key {0!r}".format(key))
        for key in keys:
            self.link.Command("KEY","{0:X}".format(KEYBOARD_KEYS[key.lower()]))
            time.sleep(KEY_TIME)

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

def Main():
    parser = argparse.ArgumentParser(description = "Control the Cybervision emulator, on the board or in the runtime.",
        formatter_class = argparse.RawDescriptionHelpFormatter,
        epilog = r"""commands:
  ls [dir]                      list the storage (SD card)
  get <file> [local]            copy a file from the storage
  put <local> [file]            copy a file to the storage
  rm <file>                     delete a file, or an empty directory
  mv <old> <new>                rename a file
  mkdir <dir>                   make a directory

  key <key> ...                 press keys of the keyboard, the emulator's own too : f1-f12
                                up down left right pageup pagedown enter esc tab space
                                delete a-z 0-9 (f12 down enter ...)
  shot [local]                  the display, as a PPM file (default shot.ppm)
  pause / resume                stop and start the Cybervision

  type <text>                   type on the keypads : A-Z 0-9, space ON, \n ENT, \b OFF,
                                \e CLR, {2} the second pad from there, {1} the first
  screen [-c]                   the screen as text (Unicode blocks ; -c in colour)
  status                        paused, typing, ready, and what the ROM waits for
  ready [-w]                    1 if the ROM is waiting (for a key or a tape) ; -w waits
  regs                          the 1802's registers
  setreg <reg> <value>          r0-rf d df p x t q ie (hex)
  peek <address> [n]            memory, as the CPU sees it (hex)
  poke <address> <byte> ...     write memory (hex)
  reset                         reset the Cybervision (memory cleared)
  tape                          the deck : the next byte, the position, the motor
  tape <file.cvt>               put a tape in the deck (on the storage, or a full path on the PC)
  tape eject|rewind|fast|real   empty it ; rewind it ; fast mode (the default) or real time
  sound [local] [seconds]       record what is played (default sound.wav, 5s, at most 30)
""")
    parser.add_argument("--port",help = "the board's port (default {0}), or tcp:host:port".format(DEFAULT_PORT))
    parser.add_argument("-r","--runtime",action = "store_true",help = "the runtime, at " + RUNTIME_PORT)
    parser.add_argument("-v","--verbose",action = "store_true",help = "show the commands sent")
    parser.add_argument("command",nargs = argparse.REMAINDER)
    args = parser.parse_args()
    if not args.command:
        parser.print_help()
        return 0
    port = args.port or (RUNTIME_PORT if args.runtime else DEFAULT_PORT)
    link = Link(port,args.verbose)
    try:
        return Run(Controller(link),args.command,args) or 0
    finally:
        link.Close()

def Need(words,low,high,usage):
    if not low <= len(words) <= high:
        raise ControlError("usage : " + usage)

def Run(c,words,args):
    command,words = words[0].lower(),words[1:]
    storage = c.storage
    if command == "ls":
        Need(words,0,1,"ls [dir]")
        for name,isDirectory,size in storage.List(words[0] if words else "/"):
            print("{0:>10}  {1}".format("<DIR>" if isDirectory else size,name + ("/" if isDirectory else "")))
    elif command == "get":
        Need(words,1,2,"get <file> [local]")
        local = words[1] if len(words) > 1 else os.path.basename(words[0])
        data = storage.ReadAll(words[0])
        open(local,"wb").write(data)
        print("{0} : {1} bytes".format(local,len(data)))
    elif command == "put":
        Need(words,1,2,"put <local> [file]")
        data = open(words[0],"rb").read()
        name = words[1] if len(words) > 1 else os.path.basename(words[0])
        storage.WriteAll(name,data,Progress(name,len(data)))
        print("{0} : {1} bytes".format(name,len(data)))
    elif command == "rm":
        Need(words,1,1,"rm <file>")
        storage.Delete(words[0])
    elif command == "mv":
        Need(words,2,2,"mv <old> <new>")
        storage.Rename(words[0],words[1])
    elif command == "mkdir":
        Need(words,1,1,"mkdir <dir>")
        storage.MakeDirectory(words[0])
    elif command == "shot":
        Need(words,0,1,"shot [local]")
        local = words[0] if words else "shot.ppm"
        c.link.Command("SHOT",Name("shot.ppm"))
        data = storage.ReadAll("shot.ppm")
        storage.Delete("shot.ppm")
        open(local,"wb").write(data)
        print("{0} : {1} bytes".format(local,len(data)))
    elif command == "sound":
        Need(words,0,2,"sound [local] [seconds]")
        local = words[0] if words else "sound.wav"
        seconds = int(words[1]) if len(words) > 1 else 5
        c.link.Command("SOUND",Name("sound.wav"),"{0:X}".format(seconds))
        time.sleep(0.5)
        while c.link.Command("SOUND").split()[0] == "1":                        # (Asking keeps the link up.)
            time.sleep(0.5)
        data = storage.ReadAll("sound.wav")
        storage.Delete("sound.wav")
        open(local,"wb").write(data)
        print("{0} : {1:.1f}s".format(local,(len(data) - 44) / 2 / 48000))
    elif command == "key":
        Need(words,1,999,"key <key> ...")
        c.Press(words)
    elif command == "type":
        Need(words,1,999,"type <text>")
        c.link.Command("TYPE",Hex(TypeBytes(" ".join(words))))
    elif command == "screen":
        Need(words,0,1,"screen [-c]")
        data = bytes.fromhex(c.link.Command("SCREEN"))
        print(ScreenText(data,words == ["-c"]))
    elif command == "status":
        p,t,r,w = c.link.Command("STATUS").split()
        print("paused {0} typing {1} ready {2} waiting for {3}".format(p,t,r,["nothing","a key","a tape"][int(w)]))
    elif command == "ready":
        Need(words,0,1,"ready [-w]")
        ok = c.Wait() if words == ["-w"] else c.Status()[2]
        print(1 if ok else 0)
        return 0 if ok else 1
    elif command == "regs":
        v = c.link.Command("REGS").split()
        r = [int(x,16) for x in v]
        for i in range(0,16,4):
            print("  ".join("R{0:X} {1:04X}".format(n,r[n]) for n in range(i,i + 4)))
        print("D {0:02X}  DF {1}  P {2:X}  X {3:X}  T {4:02X}  IE {5}  Q {6}  EF {7:04b}  IDLE {8}".format(
            r[16],r[17],r[18],r[19],r[20],r[21],r[22],r[23],r[24]))
    elif command == "setreg":
        Need(words,2,2,"setreg <reg> <value>")
        c.link.Command("SETREG",words[0].upper(),words[1].upper())
    elif command == "peek":
        Need(words,1,2,"peek <address> [n]")
        address,count = int(words[0],16),int(words[1],16) if len(words) > 1 else 0x40
        data = bytes.fromhex(c.link.Command("PEEK","{0:X}".format(address),"{0:X}".format(count)))
        for i in range(0,len(data),16):
            chunk = data[i:i + 16]
            print("{0:04X}  {1}".format((address + i) & 0xFFFF," ".join("{0:02X}".format(b) for b in chunk)))
    elif command == "poke":
        Need(words,2,999,"poke <address> <byte> ...")
        c.link.Command("POKE","{0:X}".format(int(words[0],16)),"".join("{0:02X}".format(int(w,16)) for w in words[1:]))
    elif command == "reset":
        c.link.Command("RESET")
    elif command == "tape":
        Need(words,0,1,"tape [file.cvt | eject | rewind | fast | real]")
        if not words:
            w = c.link.Command("TAPE").split()
            name = bytes.fromhex(w[6]).decode("latin-1") if len(w) > 6 else ""
            if not name:
                print("No tape")
            else:
                print("{0} : byte {1} of {2}, {3:.1f}s, the motor {4}, {5}{6}".format(name,w[0],w[1],int(w[2]) / 1000,
                    "on" if w[3] == "1" else "off","fast" if w[4] == "1" else "real time",
                    ", {0} bytes lost".format(w[5]) if w[5] != "0" else ""))
        elif words[0].lower() in ("eject","rewind","fast","real"):
            c.link.Command("TAPE",words[0].upper())
        else:
            name = words[0]
            if os.path.exists(name):                                            # A local file : the runtime opens it
                name = os.path.abspath(name)
            c.link.Command("TAPE","INSERT",Name(name))
    elif command == "pause":
        c.link.Command("PAUSE")
    elif command == "resume":
        c.link.Command("RESUME")
    else:
        raise ControlError("Unknown command {0} (-h for the commands)".format(command))

if __name__ == "__main__":
    try:
        sys.exit(Main())
    except ControlError as e:
        print("Error :",e,file = sys.stderr)
        sys.exit(1)
    except (FileNotFoundError,PermissionError) as e:
        print("Error :",e,file = sys.stderr)
        sys.exit(1)
