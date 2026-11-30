"""Plain Cardputer graphics and readable menus without artwork or 3D objects."""
from .basic import MASKS
from .draw_helpers import layout


class PlainStyle:
    key=None
    board=pieces=None
    revision=0
    error=''

    def clear(self):
        self.key=None


class Renderer:
    targets=()
    def __init__(self, draw, rounded=False, monochrome=False, touch=False, keyboard=True):
        self.draw=draw;self.assets=PlainStyle()
        self.monochrome=self.touch=self.active_3d=False
        self.keyboard=True;self.font=0;self.line=11;self.footer_font_height=8
        self.board3d=self.geometry=self.board_key=self.menu_key=None
        self.header_key=self.footer_key=self.result_data=None
        self.square_states={};self.motion_squares=set();self.sprite_cache={}
        self.scene=self

    def colors(self):
        return 0x0000,0x2104,0xFFFF,0x07FF,0xAD55

    def rect(self,x,y,w,h,color):
        if w>0 and h>0:self.draw._fill_rectangle(int(x),int(y),int(w),int(h),color)

    def outline(self,x,y,w,h,color):
        self.rect(x,y,w,1,color);self.rect(x,y+h-1,w,1,color)
        self.rect(x,y,1,h,color);self.rect(x+w-1,y,1,h,color)

    def text(self,x,y,text,color,width,font=None):
        font=self.font if font is None else font
        text=str(text)
        while text and self.draw.len(text,font)>width:text=text[:-1]
        if text:self.draw._text(int(x),int(y),text,color,font)

    def panel(self,x,y,w,h,which=1):
        self.rect(x,y,w,h,0x2104 if which else 0)

    def target(self,*args):
        pass

    def hit(self,x,y):
        return None

    def prepare(self,app):
        self.geometry=layout(int(self.draw.size.x),int(self.draw.size.y),app.split)

    def view_module(self,kind):
        if kind=='menu':return None
        from . import render_board
        return render_board

    def board(self,app):
        self.view_module('board').board_frame(self,app)

    def moving_piece(self,x,y,cell,piece):
        self.basic_piece(x,y,cell,piece)

    def notation(self,*args):
        self.view_module('board').notation(self,*args)

    def basic_piece(self,x,y,cell,piece):
        if not piece:return
        mask=MASKS[abs(piece)-1]
        fill,edge=(65535,0) if piece>0 else (0,65535)
        # Two bounded row passes preserve the outline without pixel lists/caches.
        for layer in (0,1):
            for py in range(cell):
                bits=mask[py*16//cell];start=-1
                for px in range(cell+1):
                    if px<cell and bits&(1<<(15-px*16//cell)):
                        if start<0:start=px
                    elif start>=0:
                        if layer:self.rect(x+start,y+py,px-start,1,fill)
                        else:
                            left=max(0,start-1);top=max(0,py-1)
                            self.rect(x+left,y+top,min(cell,px+1)-left,min(cell,py+2)-top,edge)
                        start=-1

    def home(self,app):
        self.menu(app,'PicoChess',app.items(),app.menu_index)

    def menu(self,app,title,items,index):
        self.board_key=None;self.header_key=self.footer_key=None
        d=self.draw;w=int(d.size.x);h=int(d.size.y)
        # 12px text replaces 8px text; four 24px rows fit the 135px display.
        row_h=24;header=20;footer=18;rows=max(1,(h-header-footer)//row_h)
        first=index//rows*rows
        d.fill_screen(0)
        self.text(4,3,title,0xFFFF,w-48,1)
        self.text(w-40,5,'%d/%d'%(index//rows+1,(len(items)+rows-1)//rows),0xAD55,38,0)
        self.rect(0,header-2,w,1,0x07FF)
        for row in range(min(rows,len(items)-first)):
            label,action,enabled=items[first+row];yy=header+row*row_h
            selected=first+row==index
            bg=0x07FF if selected else 0;fg=0 if selected else 0xFFFF if enabled else 0xAD55
            self.rect(0,yy,w,row_h-2,bg)
            adjustable=isinstance(action,tuple) and action[0]=='option'
            self.text(5,yy+4,label,fg,w-(42 if adjustable else 10),1)
            if adjustable:self.text(w-34,yy+4,'< >',fg,32,1)
        hint=app.message or ('Enter Select / Esc Back' if app.screen!='home' else 'Enter Select / Esc Exit')
        self.rect(0,h-footer,w,1,0xAD55)
        self.text(3,h-footer+3,hint,0xFFFF,w-6,1)
        d.swap()

    def close(self):
        self.square_states.clear();self.motion_squares.clear();self.sprite_cache.clear()
