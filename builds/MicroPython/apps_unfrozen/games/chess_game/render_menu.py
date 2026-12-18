"""Menu drawing loaded only while needed on compact displays."""
from .draw_helpers import layout, clock_label, footer_hint
from .rules import square_name


def home(self, app):
    """Title screen with a separate, touch-friendly primary navigation."""
    self.menu_key=None
    self.prepare(app)
    g=self.geometry; bg,panel,fg,accent,muted=self.colors()
    x,y,w,h=g['x'],g['y'],g['w'],g['h']
    self.draw.fill_screen(bg)
    roomy=h>=240 and w>=200
    title_font=3 if roomy else self.font
    from picoware.system.font import Font
    title_height=Font().get_height(title_font)
    top=y+8 if roomy else y+2
    if roomy:
        # A small pair of kings sits above the wordmark.
        cell=g['cell']; left=x+w//2-cell
        for i,piece in enumerate((6,-6)):
            if self.assets.board:
                self.draw._bytearray(left+i*cell,top,cell,cell,self.assets.square(i,piece,cell))
            else: self.basic_piece(left+i*cell,top,cell,piece)
        top+=cell+7
    title='PicoChess'
    self.text(x+max(2,(w-self.draw.len(title,title_font))//2),top,title,fg,w-4,title_font)
    top+=title_height+5
    if roomy:
        subtitle='Your next move.'
        self.text(x+(w-self.draw.len(subtitle,self.font))//2,top,subtitle,muted,w-8)
        top+=self.line+10
    self.rect(x+w//5,top,w*3//5,1,accent)
    top+=7 if roomy else 3
    bottom=y+h-(36 if self.touch else self.line+5)
    row_h=min(31,max(self.line+2,(bottom-top)//len(app.items())))
    rows=max(1,(bottom-top)//row_h)
    items=app.items(); first=(app.menu_index//rows)*rows
    card_w=min(w-12,220); left=x+(w-card_w)//2
    for row,(label,action,enabled) in enumerate(items[first:first+rows]):
        yy=top+row*row_h; selected=first+row==app.menu_index
        if selected:
            self.rect(left,yy,card_w,row_h-2,panel)
            self.outline(left,yy,card_w,row_h-2,accent)
            self.text(left+6,yy+3,'>',accent,12)
        color=fg if enabled else muted
        self.text(left+max(20,(card_w-self.draw.len(label,self.font))//2),yy+3,label,color,card_w-24)
        self.target(left,yy,card_w,row_h,('menu',first+row))
    if self.touch:
        self.menu_navigation(x,y+h-36,w,36,first,rows,len(items),True)
    else:
        hint=app.message or ('Enter to select  /  Esc to exit' if roomy else 'Enter: select')
        self.text(x+3,y+h-self.line-1,hint,fg if self.monochrome else muted,w-6)
    self.draw.swap()


def menu(self, app, title, items, index):
    self.prepare(app)
    g=self.geometry; bg,panel,fg,accent,muted=self.colors()
    x,y,w,h=g['x'],g['y'],g['w'],g['h']
    status=(app.message or self.assets.error) if self.touch else ''
    roomy=w>=240 and h>=240
    header=(34 if roomy else self.line+6)+(self.line if status else 0)
    side_art=app.screen=='end' and w>=220 and 120<=h<200
    art_size=min(80,w//3,h-header-self.line-20) if side_art else (min(128,w-16,h//3) if app.screen=='end' and h>=200 else 0)
    result_header=art_size+self.line+6 if art_size and not side_art else 0
    footer=max(self.line+2,36 if self.touch else 14)
    row_h=(36 if self.touch else 33) if roomy else max(self.line+4,22 if h>=200 else self.line+2)
    rows=max(1,(h-header-result_header-footer)//row_h)
    first=(index//rows)*rows
    menu_key=(app.screen,title,tuple(items),first,tuple(g.values()),self.assets.revision,
              app.message,app.game.reason,app.game.result,self.colors())
    full=menu_key!=self.menu_key
    previous=self.menu_selected
    self.menu_key=menu_key; self.menu_selected=index
    if full: self.draw.fill_screen(bg)
    if full:
        self.panel(x,y,w,header)
        if roomy:
            self.text(x+10,y+4,'PICOCHESS',muted,w-20,0)
            self.text(x+10,y+14,title,fg,w-58)
            page=str(index//rows+1)+'/'+str((len(items)+rows-1)//rows)
            self.text(x+w-44,y+17,page,muted,38,0)
            self.rect(x+10,y+header-5,w-20,1,accent)
        else:
            page=str(index//rows+1)+'/'+str((len(items)+rows-1)//rows) if len(items)>rows else ''
            self.text(x+4,y+3,title,accent,w-42 if page else w-8)
            if page:self.text(x+w-34,y+3,page,muted,30,0)
        if status: self.text(x+4,y+header-self.line,status,fg,w-8,0)
        if art_size:
            self.result_image(app,x+2 if side_art else x+(w-art_size)//2,y+header,art_size)
            self.text(x+4,y+header+art_size+2,app.game.reason,fg,art_size if side_art else w-8)
    for row,item in enumerate(items[first:first+rows]):
        label,action,enabled=item
        yy=y+header+result_header+row*row_h
        selected=first+row==index
        left=x+art_size+8 if side_art else (x+6 if roomy else x)
        width=w-art_size-8 if side_art else (w-12 if roomy else w)
        adjustable=isinstance(action,tuple) and action[0]=='option'
        if not full and first+row not in (previous,index):
            self.target(left,yy,width,row_h,('menu',first+row))
            if adjustable and enabled:
                self.target(left+width-42,yy,21,row_h,('option_back',action[1]))
                self.target(left+width-21,yy,21,row_h,('option_forward',action[1]))
            continue
        if not full: self.rect(left,yy,width,row_h,bg)
        if selected:
            self.rect(left,yy,width,row_h-3,panel)
            self.outline(left,yy,width,row_h-3,accent)
            self.rect(left,yy,3,row_h-3,accent)
        elif roomy: self.rect(left+5,yy+row_h-3,width-10,1,panel)
        adjustable=isinstance(action,tuple) and action[0]=='option'
        color=fg if enabled else muted
        text_x=left+10 if roomy else left+5
        text_width=width-(52 if adjustable else 30)
        if roomy and ': ' in label:
            heading,value=label.split(': ',1)
            self.text(text_x,yy+4,heading,muted,text_width,0)
            self.text(text_x,yy+15,value,color,text_width)
        else:
            self.text(text_x,yy+(row_h-self.line)//2,label,color,text_width)
        self.target(left,yy,width,row_h,('menu',first+row))
        if adjustable:
            self.text(left+width-36,yy+(row_h-self.line)//2,'<',color,12)
            self.text(left+width-16,yy+(row_h-self.line)//2,'>',color,12)
            if enabled:
                self.target(left+width-42,yy,21,row_h,('option_back',action[1]))
                self.target(left+width-21,yy,21,row_h,('option_forward',action[1]))
        elif enabled:
            self.text(left+width-16,yy+(row_h-self.line)//2,'>',accent,12)
    if self.touch:
        self.menu_navigation(x,y+h-footer,w,footer,first,rows,len(items))
        self.draw.swap()
        return
    fy=y+h-footer; back_width=min(78,w//2)
    self.panel(x,fy,w,footer)
    self.rect(x,fy,w,1,fg if self.monochrome else muted)
    self.rect(x+w-back_width,fy,1,footer,fg if self.monochrome else muted)
    label='Esc Back' if self.keyboard else 'Back'
    ty=fy+(footer-self.footer_font_height)//2
    self.text(x+w-back_width+(back_width-self.draw.len(label,0))//2,ty,label,fg,back_width-4,0)
    self.target(x+w-back_width,fy,back_width,footer,('back',0))
    hint=app.message or self.assets.error or ('Arrows / Enter' if self.keyboard else 'Select')
    self.text(x+3,ty,hint,fg if self.monochrome else muted,w-back_width-6,0)
    self.target(x,y,w,header,('back',0))
    self.draw.swap()


def menu_navigation(self, x, y, w, h, first, rows, count, home=False):
    """Keep every menu page reachable without keyboard or swipe events."""
    _,_,fg,_,muted=self.colors()
    pages=max(1,(count+rows-1)//rows)
    page=first//rows
    labels=('Prev','Exit' if home else 'Back','Next')
    actions=(('menu_page',((page-1)%pages)*rows),('back',0),
             ('menu_page',((page+1)%pages)*rows))
    for i,label in enumerate(labels):
        left=x+i*w//3; width=x+(i+1)*w//3-left
        self.panel(left,y,width,h)
        self.rect(left,y,width,1,muted)
        if i: self.rect(left,y,1,h,muted)
        enabled=i==1 or pages>1
        if i!=1 and pages==1: label=''
        self.text(left+max(2,(width-self.draw.len(label,0))//2),
                  y+(h-self.footer_font_height)//2,label,fg,width-4,0)
        if enabled: self.target(left,y,width,h,actions[i])


def result_image(self, app, x, y, side):
    name=app.result_art()
    if self.monochrome or not app.options['assets'] or not name:
        winner=1 if app.game.result=='1-0' else -1
        piece=6*(winner if app.game.mode in (1,2) else app.game.human)
        self.basic_piece(x+side//4,y+side//4,side//2,piece)
        return
    try:
        # A full 32 KiB read can fail after 3D play on a fragmented heap.
        source_row=bytearray(128*2)
        row=source_row if side==128 else bytearray(side*2)
        path=app.store.storage.vfs_prefix+'/picoware/apps/games/chess_game/assets/'+name+'.bin'
        with open(path,'rb') as source:
            if source.seek(0,2)!=128*128*2: raise ValueError('Invalid result artwork')
            for yy in range(side):
                source.seek((yy*128//side)*128*2)
                if source.readinto(source_row)!=128*2: raise ValueError('Invalid result artwork row')
                if side!=128:
                    for xx in range(side):
                        src=(xx*128//side)*2
                        row[xx*2]=source_row[src]; row[xx*2+1]=source_row[src+1]
                self.draw._bytearray(x,y+yy,side,1,row)
    except (OSError,ValueError,TypeError,MemoryError):
        self.basic_piece(x+side//4,y+side//4,side//2,6)
