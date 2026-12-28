# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Honey Badger Universe LLC
"""Pebble Pal Micro: local-first pocket pet, bounded state and two save slots."""
VERSION="0.1.0"
ACTIONS=("Feed","Pet","Polish","Nap / wake","Talk","Walk","Play")
SLOTS=("picoware/pebblepal-a.txt","picoware/pebblepal-b.txt")
def checksum(s):
    h=2166136261
    for c in s:
        h=((h^ord(c))*16777619)&0xffffffff
    return h
class Pet:
    def __init__(self):
        self.fullness=70; self.happiness=80; self.energy=100; self.clean=90; self.bond=10
        self.level=1; self.xp=0; self.sleeping=False; self.seq=0
    def clamp(self):
        for name in ("fullness","happiness","energy","clean","bond"):
            setattr(self,name,max(0,min(100,getattr(self,name))))
    def reward(self,n):
        self.xp+=n
        if self.xp>=30+self.level*20:
            self.xp-=30+self.level*20; self.level+=1
    def care(self,i):
        if self.sleeping and i not in (1,3): return "Zzz... wake me later."
        if i in (5,6) and self.energy<15: return "A little rest first?"
        if i==0:
            self.fullness+=15; self.happiness+=3; self.clean-=3; self.bond+=2; self.reward(5); msg="Yum! Pebbles!"
        elif i==1:
            self.happiness+=0 if self.sleeping else 10; self.bond+=1 if self.sleeping else 5; self.reward(4); msg="You're my favorite human."
        elif i==2:
            self.clean+=25; self.happiness+=8; self.bond+=3; self.reward(4); msg="Look at me sparkle!"
        elif i==3:
            self.sleeping=not self.sleeping
            if self.sleeping: self.reward(3)
            msg="Sweet dreams..." if self.sleeping else "Good morning!"
        elif i==4:
            self.happiness+=5; self.bond+=4; self.reward(3); msg="Life is pretty solid."
        elif i==5:
            self.energy-=12; self.happiness+=10; self.fullness-=5; self.bond+=4; self.reward(6); msg="Lovely walk!"
        else:
            self.energy-=8; self.happiness+=12; self.bond+=3; self.reward(5); msg="Rock on!"
        self.clamp()
        return msg
    def tick(self):
        # Active-session minutes only; never punish a pal for being offline.
        def down(v,n,f): return min(v,max(f,v-n))
        self.fullness=down(self.fullness,1,35)
        if self.sleeping: self.energy+=8
        else:
            self.happiness=down(self.happiness,1,40); self.energy=down(self.energy,1,30); self.clean=down(self.clean,1,45)
        self.clamp()
    def encode(self):
        data="1,%d,%d,%d,%d,%d,%d,%d,%d,%d"%(self.seq,self.fullness,self.happiness,self.energy,self.clean,self.bond,self.level,self.xp,int(self.sleeping))
        return data+","+str(checksum(data))
    @staticmethod
    def decode(text):
        try:
            if not isinstance(text,str) or not text or len(text)>160: return None
            data,cs=text.rsplit(",",1)
            if not cs.isdigit() or int(cs)!=checksum(data): return None
            parts=data.split(",")
            if len(parts)!=10 or not all(x.isdigit() and len(x)<=10 for x in parts): return None
            version,seq,f,h,e,c,b,level,xp,sleep=[int(x) for x in parts]
            if version!=1 or seq>1000000000 or not all(0<=x<=100 for x in (f,h,e,c,b)) or not 1<=level<=1000000 or not 0<=xp<30+level*20 or sleep not in (0,1): return None
            p=Pet(); p.seq=seq; p.fullness=f; p.happiness=h; p.energy=e; p.clean=c; p.bond=b; p.level=level; p.xp=xp; p.sleeping=bool(sleep)
            return p
        except (ValueError,TypeError): return None
class Session:
    def __init__(self,storage):
        self.storage=storage; self.cursor=0; self.dirty=True; self.last=0
        self.pet=Pet(); self.message="Hello, friend!"; self.readonly=False
        had=False; best=None
        for path in SLOTS:
            if storage.exists(path):
                had=True
                p=Pet.decode(storage.read(path,count=161))
                if p and (best is None or p.seq>best.seq): best=p
        if best: self.pet=best; self.message="Welcome back!"
        elif had: self.readonly=True; self.message="Save unreadable (read-only)"
    def save(self):
        if self.readonly: return False
        self.pet.seq+=1
        path=SLOTS[self.pet.seq%2]
        data=self.pet.encode()
        if not self.storage.write(path,data) or self.storage.read(path,count=161)!=data:
            self.pet.seq-=1
            self.message="Save failed"
            return False
        return True
    def key(self,b,k):
        if k in (b.BUTTON_BACK,b.BUTTON_ESCAPE,b.BUTTON_Q): return False
        if k==b.BUTTON_UP or k==b.BUTTON_LEFT: self.cursor=(self.cursor-1)%len(ACTIONS); self.dirty=True
        elif k==b.BUTTON_DOWN or k==b.BUTTON_RIGHT: self.cursor=(self.cursor+1)%len(ACTIONS); self.dirty=True
        elif k in (b.BUTTON_ENTER,b.BUTTON_CENTER):
            self.message=self.pet.care(self.cursor); self.save(); self.dirty=True
        return True
    def render(self,d):
        w,h=d.size.x,d.size.y; font=d.get_font(0); fh=max(10,font.height+2); fw=font.width+font.spacing
        bg,ink,accent=0xFFDC,0x2945,0x0C56
        d.fill_screen(bg); d._fill_rectangle(0,0,w,fh+4,accent)
        def t(x,y,s,c=ink):
            if y+fh<=h and x<w: d._text(x,y,s[:max(0,(w-x)//fw)],c,0)
        t(4,2,"Pebble Pal Micro",0xFFFF)
        p=self.pet
        # Pixel-art pal, scaled to screen; no external assets.
        sprite=("0001111000","0012222100","0122222210","1223223221","1222222221","1222332221","0122222210","0011111100")
        scale=max(2,min(9,w//27,(h-fh*5)//10))
        x0=5; y0=fh+10
        for yy,line in enumerate(sprite):
            for xx,c in enumerate(line):
                if c!="0":
                    color=0x6B6D if c=="1" else 0xC618 if c=="2" else 0x2945
                    if p.sleeping and yy==3 and c=="3": color=0xC618
                    d._fill_rectangle(x0+xx*scale,y0+yy*scale,scale,scale,color)
        if p.sleeping: t(x0+scale,y0+8*scale,"Zzz")
        bx=max(x0+10*scale+8,w//3); bw=max(6,w-bx-4); y=fh+5
        compact=h<5*(fh+5)+3*fh+6
        for name,value,col in (("Food",p.fullness,0xCC40),("Happy",p.happiness,0xFBA0),("Energy",p.energy,0x05E0),("Clean",p.clean,0x04FF),("Bond",p.bond,0xD81F)):
            t(bx,y,name+" "+str(value))
            if not compact: d._fill_rectangle(bx,y+fh,bw,3,0xC618); d._fill_rectangle(bx,y+fh,bw*value//100,3,col)
            y+=fh+1 if compact else fh+5
        # Compact selection, no separate care screen.
        sy=max(y,y0+8*scale+fh)+3
        if sy+(len(ACTIONS)+2)*fh<=h:
            t(4,sy,"Level %d  XP %d"%(p.level,p.xp))
            for i,label in enumerate(ACTIONS):
                t(4,sy+(i+1)*fh,("> " if i==self.cursor else "  ")+label,accent if i==self.cursor else ink)
        else:
            t(4,h-2*fh-1,"> "+ACTIONS[self.cursor]+" L"+str(p.level),accent)
        t(4,h-fh,self.message)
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
    from time import ticks_ms,ticks_diff
    from picoware.system import buttons
    s=_state
    if s is None: return
    if not s.key(buttons,view_manager.button):
        view_manager.back(); return
    now=ticks_ms()
    if ticks_diff(now,s.last)>=60000:
        s.pet.tick(); s.last=now; s.save(); s.dirty=True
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
