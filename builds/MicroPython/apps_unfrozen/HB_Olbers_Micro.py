# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Honey Badger Universe LLC
"""HB Olbers Micro: original CHIP-8, cooperative frame loop."""
VERSION="0.1.0"
FONT=bytes((
  0xF0,0x90,0x90,0x90,0xF0, 0x20,0x60,0x20,0x20,0x70,
  0xF0,0x10,0xF0,0x80,0xF0, 0xF0,0x10,0xF0,0x10,0xF0,
  0x90,0x90,0xF0,0x10,0x10, 0xF0,0x80,0xF0,0x10,0xF0,
  0xF0,0x80,0xF0,0x90,0xF0, 0xF0,0x10,0x20,0x40,0x40,
  0xF0,0x90,0xF0,0x90,0xF0, 0xF0,0x90,0xF0,0x10,0xF0,
  0xF0,0x90,0xF0,0x90,0x90, 0xE0,0x90,0xE0,0x90,0xE0,
  0xF0,0x80,0x80,0x80,0xF0, 0xE0,0x90,0x90,0x90,0xE0,
  0xF0,0x80,0xF0,0x80,0xF0, 0xF0,0x80,0xF0,0x80,0x80))
# Original diagnostic ROM: draw hexadecimal HBU-style 8 and loop.
DEMO=bytes((0x00,0xE0,0x60,0x1D,0x61,0x0D,0x62,0x08,0xF2,0x29,0xD0,0x15,0x12,0x0C))
KEYCHARS="1234QWERASDFZXCV"
KEYVALS=(1,2,3,12,4,5,6,13,7,8,9,14,10,0,11,15)
class Machine:
    def __init__(self,rom):
        if not 2<=len(rom)<=3584 or len(rom)%2:
            raise ValueError("Invalid ROM size")
        self.mem=bytearray(4096)
        self.mem[0x50:0x50+len(FONT)]=FONT
        self.mem[0x200:0x200+len(rom)]=rom
        self.pc=0x200; self.i=0
        self.v=bytearray(16); self.stack=[]
        self.fb=bytearray(2048)
        self.delay=0; self.sound=0; self.keys=0
        self.waiting=-1; self.error=""; self.changed=True; self.cycles=0
        self.seed=12345
    def check(self,start,n):
        if start<0 or n<0 or start+n>4096: raise ValueError("Memory bounds")
    def random_byte(self):
        self.seed=(1103515245*self.seed+12345)&0x7fffffff
        return (self.seed>>16)&255
    def press(self,key):
        self.keys=1<<key
        if self.waiting>=0:
            self.v[self.waiting]=key; self.waiting=-1
    def tick(self):
        self.delay=max(0,self.delay-1); self.sound=max(0,self.sound-1)
    def step(self):
        if self.error or self.waiting>=0: return
        try:
            self.check(self.pc,2)
            op=self.mem[self.pc]<<8|self.mem[self.pc+1]; self.pc+=2
            top=op>>12; x=(op>>8)&15; y=(op>>4)&15; n=op&15; nn=op&255; addr=op&4095
            v=self.v; a=v[x]; b=v[y]
            if op==0x00E0:
                self.fb[:]=bytes(2048); self.changed=True
            elif op==0x00EE:
                if not self.stack: raise ValueError("Stack underflow")
                self.pc=self.stack.pop()
            elif top==1: self.pc=addr
            elif top==2:
                if len(self.stack)>=16: raise ValueError("Stack overflow")
                self.stack.append(self.pc); self.pc=addr
            elif top==3: self.pc+=2 if a==nn else 0
            elif top==4: self.pc+=2 if a!=nn else 0
            elif top==5 and n==0: self.pc+=2 if a==b else 0
            elif top==6: v[x]=nn
            elif top==7: v[x]=(a+nn)&255
            elif top==8:
                if n==0: v[x]=b
                elif n==1: v[x]=a|b
                elif n==2: v[x]=a&b
                elif n==3: v[x]=a^b
                elif n==4: v[x]=(a+b)&255; v[15]=int(a+b>255)
                elif n==5: v[15]=int(a>=b); v[x]=(a-b)&255
                elif n==6: v[15]=a&1; v[x]=a>>1
                elif n==7: v[15]=int(b>=a); v[x]=(b-a)&255
                elif n==14: v[15]=a>>7; v[x]=(a<<1)&255
                else: raise ValueError("Unsupported ALU")
            elif top==9 and n==0: self.pc+=2 if a!=b else 0
            elif top==10: self.i=addr
            elif top==11: self.pc=addr+v[0]
            elif top==12: v[x]=self.random_byte()&nn
            elif top==13 and n:
                self.check(self.i,n)
                collide=0
                for row in range(n):
                    sprite=self.mem[self.i+row]
                    for bit in range(8):
                        if sprite&(128>>bit):
                            at=((b+row)%32)*64+(a+bit)%64
                            collide|=self.fb[at]
                            self.fb[at]^=1
                v[15]=collide; self.changed=True
            elif top==14 and nn in (0x9E,0xA1):
                down=a<16 and bool(self.keys&(1<<a))
                if down==(nn==0x9E): self.pc+=2
            elif top==15:
                if nn==7: v[x]=self.delay
                elif nn==10:
                    if self.keys:
                        for key in range(16):
                            if self.keys & (1<<key): v[x]=key; break
                    else: self.waiting=x
                elif nn==0x15: self.delay=a
                elif nn==0x18: self.sound=a
                elif nn==0x1E: self.i=(self.i+a)&4095
                elif nn==0x29: self.i=0x50+(a&15)*5
                elif nn==0x33:
                    self.check(self.i,3); self.mem[self.i]=a//100; self.mem[self.i+1]=a//10%10; self.mem[self.i+2]=a%10
                elif nn in (0x55,0x65):
                    self.check(self.i,x+1)
                    for j in range(x+1):
                        if nn==0x55: self.mem[self.i+j]=v[j]
                        else: v[j]=self.mem[self.i+j]
                    self.i=(self.i+x+1)&4095
                else: raise ValueError("Unsupported F opcode")
            else: raise ValueError("Unsupported opcode %04X"%op)
            self.cycles+=1
        except (ValueError,IndexError) as e:
            self.error=str(e)
class Session:
    def __init__(self,storage):
        self.storage=storage
        self.rom=DEMO; self.name="Demo 8"; self.cpu=Machine(DEMO)
        self.paused=False; self.select=False; self.files=[]; self.cursor=0; self.dirty=True
        self.speed=10; self.last=0; self.message=""
    def catalog(self):
        self.files=["Demo 8"]
        try:
            for e in self.storage.read_directory("picoware/olbers"):
                name=e.get("filename","")
                if not e.get("is_directory") and name.lower().endswith(".ch8") and "/" not in name and "\\" not in name and len(name)<80 and 2<=e.get("size",0)<=3584:
                    self.files.append(name)
                if len(self.files)>=40: break
        except Exception: pass
        self.cursor=0; self.select=True; self.paused=True
    def load(self):
        name=self.files[self.cursor]
        rom=DEMO if self.cursor==0 else self.storage.read("picoware/olbers/"+name,"rb",count=3585)
        try:
            cpu=Machine(rom)
            self.rom=rom; self.cpu=cpu; self.name=name; self.select=False; self.paused=False; self.message=""
        except (ValueError,TypeError) as e: self.message=str(e)
    def key(self,b,k):
        if k==b.BUTTON_NONE: return True
        self.dirty=True
        if k in (b.BUTTON_ESCAPE,b.BUTTON_BACK):
            if self.select: self.select=False; self.paused=True; return True
            return False
        if self.select:
            if k==b.BUTTON_UP: self.cursor=(self.cursor-1)%len(self.files)
            elif k==b.BUTTON_DOWN: self.cursor=(self.cursor+1)%len(self.files)
            elif k in (b.BUTTON_CENTER,b.BUTTON_ENTER): self.load()
        elif k==b.BUTTON_P: self.paused=not self.paused
        elif k==b.BUTTON_N: self.paused=True; self.cpu.step()
        elif k==b.BUTTON_G: self.cpu=Machine(self.rom)
        elif k==b.BUTTON_L: self.catalog()
        elif k==b.BUTTON_PLUS: self.speed=min(30,self.speed+2)
        elif k==b.BUTTON_MINUS: self.speed=max(2,self.speed-2)
        else:
            for i,c in enumerate(KEYCHARS):
                if k==getattr(b,"BUTTON_"+c,-999): self.cpu.press(KEYVALS[i]); break
        return True
    def render(self,d):
        w,h=d.size.x,d.size.y; font=d.get_font(0); fh=max(10,font.height+2); fw=font.width+font.spacing
        d.fill_screen(0x0841); d._fill_rectangle(0,0,w,fh+4,0x13AD)
        def t(y,s,c=0xFFFF):
            if y+fh<=h: d._text(3,y,s[:max(0,(w-6)//fw)],c,0)
        t(2,"HB Olbers Micro")
        if self.select:
            n=max(1,(h-fh*3)//fh); start=max(0,self.cursor-n+1)
            for i,name in enumerate(self.files[start:start+n],start):
                t(fh+5+(i-start)*fh,("> " if i==self.cursor else "  ")+name,0xFFE0 if i==self.cursor else 0xFFFF)
            t(h-fh,self.message or "Enter load / Back")
        else:
            scale=max(1,min(w//64,(h-fh*3-7)//32))
            x0=(w-64*scale)//2; y0=fh+5
            d._fill_rectangle(x0,y0,64*scale,32*scale,0)
            for y in range(32):
                for x in range(64):
                    if self.cpu.fb[y*64+x]: d._fill_rectangle(x0+x*scale,y0+y*scale,scale,scale,0x07E0)
            t(h-fh*2,self.cpu.error or ("%s %s PC:%03X"%(self.name,"PAUSE" if self.paused else "RUN",self.cpu.pc)))
            t(h-fh,"P pause N step G reset L ROM")
        d.swap()
_state=None
def start(view_manager):
    global _state
    if view_manager.draw.size.x<128 or view_manager.draw.size.y<128: return False
    from time import ticks_ms
    _state=Session(view_manager.storage); _state.last=ticks_ms()
    _state.render(view_manager.draw); _state.dirty=False
    return True
def run(view_manager):
    from picoware.system import buttons
    from time import ticks_ms,ticks_diff
    s=_state
    if s is None: return
    if not s.key(buttons,view_manager.button): view_manager.back(); return
    now=ticks_ms(); elapsed=ticks_diff(now,s.last)
    if not s.paused and not s.select and elapsed>=17:
        for _ in range(min(4,elapsed//17)):
            for i in range(s.speed): s.cpu.step()
            s.cpu.tick()
        s.cpu.keys=0; s.last=now
        if s.cpu.changed or s.cpu.error or s.cpu.cycles%120==0: s.dirty=True; s.cpu.changed=False
    elif s.paused: s.last=now
    if s.dirty: s.render(view_manager.draw); s.dirty=False
def stop(view_manager):
    global _state
    _state=None
    from gc import collect
    collect()


# License
# MIT License
#
# Copyright (c) 2026 Honey Badger Universe LLC
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.
