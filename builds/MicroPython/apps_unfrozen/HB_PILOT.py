# SPDX-License-Identifier: MIT
# Copyright (c) 1981-2026 James Temple; 2026 Honey Badger Universe LLC
"""HB PILOT Micro: bounded portable teaching dialect, independent implementation."""
VERSION = "0.1.0"
SAMPLES = (
    ("Hello", "T:Hello, PicoWare!\nT:Welcome to HB PILOT.\nE:"),
    ("Quiz", "T:What is 2 + 2?\nA:\nM:4\nY:T:Correct!\nN:T:Try again next time.\nE:"),
    ("Count", "C:A=1\n%L:T:Count #A\nB:A\nX:A<6\nY:J:L\nE:"),
)
def index(c):
    if len(c) != 1 or not "A" <= c <= "Z":
        raise ValueError("Expected A-Z")
    return ord(c)-65

class Pilot:
    def __init__(self, source):
        if len(source) > 1800:
            raise ValueError("Program too long")
        self.lines = source.split("\n")
        if len(self.lines) > 24 or any(len(x)>63 for x in self.lines):
            raise ValueError("24 lines, 63 chars each")
        self.labels = {}
        for i, line in enumerate(self.lines):
            if line.startswith("%"):
                if len(line)<3 or line[2]!=":":
                    raise ValueError("Invalid label")
                k = line[1]
                index(k)
                if k in self.labels:
                    raise ValueError("Duplicate label")
                self.labels[k] = i
        self.v = [0]*26
        self.s = [""]*26
        self.pc = 0
        self.stack = []
        self.out = []
        self.answer = ""
        self.match = False
        self.waiting = None
        self.done = False
        self.steps = 0

    def emit(self, text):
        self.out.append(text[:120])
        if len(self.out)>30:
            self.out.pop(0)

    def operand(self, s):
        if len(s)==1 and "A"<=s<="Z":
            return self.v[index(s)]
        if 1<=len(s)<=2 and all("0"<=c<="9" for c in s):
            return int(s)
        raise ValueError("Bad operand")

    def render_text(self, p):
        out=""
        i=0
        while i<len(p):
            c=p[i]
            if c in "#$" and i+1<len(p):
                k=index(p[i+1])
                out+=str(self.v[k]) if c=="#" else self.s[k]
                i+=2
            else:
                out+=c
                i+=1
        return out

    def submit(self, text):
        if self.waiting is None:
            return
        p=self.waiting
        self.waiting=None
        try:
            if p.startswith("#"):
                if not 1<=len(text)<=2 or not all("0"<=c<="9" for c in text):
                    raise ValueError("Expected 0-99")
                self.v[index(p[1:])]=int(text)
            elif p.startswith("$"):
                self.s[index(p[1:])]=text[:14]
            else:
                self.answer=text[:48]
            self.emit("> "+text)
        except ValueError as e:
            self.error(e)

    def error(self, e):
        self.emit("Error line {}: {}".format(self.pc, e))
        self.done=True

    def step(self):
        if self.done or self.waiting is not None:
            return
        if self.pc>=len(self.lines):
            self.done=True
            return
        if self.steps>=4096:
            self.error("Step limit")
            return
        self.steps+=1
        line=self.lines[self.pc]
        self.pc+=1
        if line.startswith("%"):
            line=line[3:]
        if not line:
            return
        try:
            while True:
                if len(line)<2 or line[1]!=":":
                    raise ValueError("Expected command:")
                op,p=line[0],line[2:]
                if op not in "YN":
                    break
                if self.match != (op=="Y"):
                    return
                line=p
            if op=="T":
                self.emit(self.render_text(p))
            elif op=="A":
                if p:
                    if p[0] not in "#$":
                        raise ValueError("Bad input")
                    index(p[1:])
                self.waiting=p
            elif op=="M":
                self.match=any(x and self.answer.startswith(x) for x in p.split(","))
            elif op in "BZ":
                k=index(p)
                self.v[k]=0 if op=="Z" else (self.v[k]+1)%100
            elif op in "JU":
                if p not in self.labels:
                    raise ValueError("Unknown label")
                if op=="U":
                    if len(self.stack)>=16:
                        raise ValueError("Return stack full")
                    self.stack.append(self.pc)
                self.pc=self.labels[p]
            elif op=="R":
                if p or not self.stack:
                    raise ValueError("No return address")
                self.pc=self.stack.pop()
            elif op in "CX":
                if op=="C":
                    if len(p)<3 or p[1]!="=":
                        raise ValueError("Bad assignment")
                    k=index(p[0])
                    p=p[2:]
                ops="+-*/" if op=="C" else "=<>"
                pos=next((i for i in range(1,len(p)) if p[i] in ops),-1)
                if pos<0:
                    if op=="X":
                        raise ValueError("Expected comparison")
                    self.v[k]=self.operand(p)
                else:
                    a=self.operand(p[:pos]); b=self.operand(p[pos+1:]); c=p[pos]
                    if op=="C":
                        if c=="+": n=a+b
                        elif c=="-": n=a-b
                        elif c=="*": n=a*b
                        else:
                            if not b: raise ValueError("Division by zero")
                            n=a//b
                        self.v[k]=n%100
                    else:
                        self.match=(a==b if c=="=" else a<b if c=="<" else a>b)
            elif op=="E":
                if p: raise ValueError("Unexpected argument")
                self.done=True
                self.emit("Program ended")
            else:
                raise ValueError("Unknown command")
        except (ValueError, IndexError) as e:
            self.error(e)

def char(b,k):
    if b.BUTTON_A<=k<=b.BUTTON_Z: return chr(65+k-b.BUTTON_A)
    if b.BUTTON_0<=k<=b.BUTTON_9: return chr(48+k-b.BUTTON_0)
    for name,c in (("SPACE"," "),("COLON",":"),("HASH","#"),("DOLLAR","$"),("PERCENT","%"),("COMMA",","),("PLUS","+"),("MINUS","-"),("ASTERISK","*"),("SLASH","/"),("EQUAL","="),("LESS_THAN","<"),("GREATER_THAN",">"),("QUESTION","?"),("PERIOD","."),("EXCLAMATION","!")):
        if k==getattr(b,"BUTTON_"+name,-999): return c
    return ""

class Session:
    def __init__(self):
        self.menu=0
        self.mode="menu"
        self.source=SAMPLES[0][1]
        self.lines=self.source.split("\n")
        self.row=0
        self.vm=None
        self.answer=""
        self.message=""
        self.dirty=True
    def launch(self):
        try:
            self.vm=Pilot("\n".join(self.lines))
            self.mode="run"
            self.answer=""
        except ValueError as e:
            self.message=str(e)
    def key(self,b,k,storage):
        if k==b.BUTTON_NONE: return True
        self.dirty=True
        back=k in (b.BUTTON_BACK,b.BUTTON_ESCAPE)
        enter=k in (b.BUTTON_CENTER,b.BUTTON_ENTER)
        if self.mode=="menu":
            if back: return False
            if k==b.BUTTON_UP: self.menu=(self.menu-1)%7
            elif k==b.BUTTON_DOWN: self.menu=(self.menu+1)%7
            elif enter:
                if self.menu<3:
                    self.lines=SAMPLES[self.menu][1].split("\n")
                    self.launch()
                elif self.menu==3: self.mode="edit"; self.row=0
                elif self.menu==4: self.launch()
                elif self.menu==5:
                    if storage.write("picoware/hbpilot.txt","\n".join(self.lines)):
                        self.message="Saved"
                    else: self.message="Save failed"
                else:
                    try:
                        src=storage.read("picoware/hbpilot.txt",count=1801)
                        if not src: raise ValueError("No saved program")
                        Pilot(src)
                        self.lines=src.split("\n")
                        self.message="Loaded"
                    except ValueError as e: self.message=str(e)
        elif self.mode=="edit":
            if back: self.mode="menu"
            elif k==b.BUTTON_F2: self.launch()
            elif k==b.BUTTON_UP: self.row=max(0,self.row-1)
            elif k==b.BUTTON_DOWN: self.row=min(len(self.lines)-1,self.row+1)
            elif k==b.BUTTON_BACKSPACE: self.lines[self.row]=self.lines[self.row][:-1]
            elif enter and len(self.lines)<24:
                self.lines.insert(self.row+1,"")
                self.row+=1
            else:
                c=char(b,k)
                if c and len(self.lines[self.row])<63: self.lines[self.row]+=c
        elif self.mode=="run":
            if back: self.mode="menu"; self.vm=None
            elif self.vm.waiting is not None:
                if enter: self.vm.submit(self.answer); self.answer=""
                elif k==b.BUTTON_BACKSPACE: self.answer=self.answer[:-1]
                elif len(self.answer)<48: self.answer+=char(b,k)
        return True
    def render(self,d):
        w,h=d.size.x,d.size.y
        f=0
        font=d.get_font(f); fh=max(10,font.height+2); fw=font.width+font.spacing
        d.fill_screen(0xFFFF)
        d._fill_rectangle(0,0,w,fh+4,0x14A5)
        def t(y,s,color=0x18E3):
            if y+fh<=h: d._text(4,y,s[:max(0,(w-8)//fw)],color,f)
        t(2,"HB PILOT",0xFFFF)
        y=fh+6
        if self.mode=="menu":
            for i,label in enumerate(["Hello lesson","Quiz lesson","Count lesson","Edit program","Run current program","Save program","Load program"]):
                t(y+i*fh,("> " if i==self.menu else "  ")+label,0x03B0 if i==self.menu else 0x18E3)
            t(h-fh*2,self.message)
            t(h-fh,"Arrows / Enter / Back")
        elif self.mode=="edit":
            n=max(1,(h-y)//fh-2)
            start=max(0,self.row-n+1)
            for i,line in enumerate(self.lines[start:start+n],start):
                t(y+(i-start)*fh,(">" if i==self.row else " ")+str(i+1)+":"+line)
            t(h-fh*2,"F2 Run  Back Menu")
            t(h-fh,"Type command / Enter line")
        else:
            n=max(1,(h-y)//fh-2)
            for i,line in enumerate(self.vm.out[-n:]): t(y+i*fh,line)
            t(h-fh*2,("? "+self.answer) if self.vm.waiting is not None else ("Done" if self.vm.done else "Running"))
            t(h-fh,"Back: stop / menu")
        d.swap()
_state=None
def start(view_manager):
    global _state
    if view_manager.draw.size.x<128 or view_manager.draw.size.y<128: return False
    _state=Session()
    _state.render(view_manager.draw)
    _state.dirty=False
    return True
def run(view_manager):
    from picoware.system import buttons
    s=_state
    if s is None: return
    if not s.key(buttons,view_manager.button,view_manager.storage):
        view_manager.back(); return
    if s.vm and not s.vm.done and s.vm.waiting is None:
        for _ in range(8): s.vm.step()
        s.dirty=True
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
