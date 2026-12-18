"""Board drawing loaded only while needed on compact displays."""
from .draw_helpers import layout, clock_label, footer_hint
from .rules import square_name


def board_frame(self, app):
    wants_3d=app.options.get('view3d',False) and not self.monochrome
    if wants_3d!=self.active_3d:
        self.board_key=None; self.sprite_cache.clear()
    self.active_3d=wants_3d
    if wants_3d:
        if self.board3d is None:
            # Release the previous view's artwork before native allocation.
            self.prepare(app)
            from .board3d import Board3D
            self.board3d=Board3D(self)
        self.menu_key=None
        self.board3d.draw(app)
        return
    self.menu_key=None
    self.prepare(app)
    g=self.geometry; d=self.draw
    bg,panel,fg,accent,muted=self.colors()
    key=(tuple(g.values()),app.flipped,self.assets.key,self.assets.revision,self.colors())
    full=key!=self.board_key
    self.board_key=key
    if full:
        d.fill_screen(bg)
        self.square_states.clear()
    x,y,w,h=g['x'],g['y'],g['w'],g['h']
    game=app.replay or app.game
    position=app.replay_position if app.replay else game.position
    clocks=game.clock_history[app.replay_index] if app.replay and app.replay_index<len(game.moves) else game.clocks
    thinking=not app.replay and game.result=='*' and app.search is not None and not app.search.done
    header_key=(tuple(clocks),game.time_control,position.turn,game.result,app.move_notice if not app.replay else '',thinking)
    if full or header_key!=self.header_key:
        self.header_key=header_key
        self.panel(x,y,w,g['header'])
        # Reserve the right side for turn and search status; no animated redraws.
        turn=('White' if position.turn==1 else 'Black') if w>=240 else ('W' if position.turn==1 else 'B')
        if not app.replay and game.result!='*': turn='End'
        turn_w=d.len('White' if w>=240 else 'End',self.font)+8
        cpu_label='CPU...' if w>=180 else 'CPU'
        cpu_w=d.len(cpu_label,self.font)+6
        clock_w=max(1,(w-turn_w-cpu_w-8)//2)
        ty=y+(1 if g['compact'] else 7)
        notice=app.move_notice if not app.replay else ''
        if notice:
            self.text(x+2,y+(g['header']-self.footer_font_height)//2,notice,fg if self.monochrome else accent,clock_w*2-4,0)
        else:
            for side in range(2):
                label=('W ' if side==0 else 'B ')+clock_label(clocks[side],game.time_control)
                tx=x+side*clock_w+2
                active=(position.turn==1)==(side==0)
                self.text(tx,ty,label,accent if active else fg,clock_w-4)
        turn_x=x+w-cpu_w-turn_w-4
        pill_y=y if g['compact'] else y+3
        pill_h=10 if g['compact'] else 18
        turn_bg=0xFFFF if position.turn==1 else 0
        turn_fg=0 if position.turn==1 else 0xFFFF
        self.rect(turn_x,pill_y,turn_w,pill_h,turn_bg)
        self.outline(turn_x,pill_y,turn_w,pill_h,turn_fg)
        self.text(turn_x+4,ty,turn,turn_fg,turn_w-8)
        if thinking:
            self.text(x+w-cpu_w+2,ty,cpu_label,accent,cpu_w-4)
    cell,bx,by=g['cell'],g['bx'],g['by']
    last=game.moves[app.replay_index-1] if app.replay and app.replay_index else game.moves[-1] if not app.replay and game.moves else None
    legal=app.destinations if not app.replay else ()
    checked=position.board.index(position.turn*6) if position.in_check() else -1
    # Restore only the old/current sprite footprints, not the entire move path.
    moving=set(); sprites=[]
    if app.motion:
        fraction=app.motion.fraction()
        for source,target,piece in app.motion.slides:
            sx,sy=source&7,7-(source>>4)
            tx,ty=target&7,7-(target>>4)
            if app.flipped: sx,sy,tx,ty=7-sx,7-sy,7-tx,7-ty
            ox=sx*cell+(tx-sx)*cell*fraction//1024
            oy=sy*cell+(ty-sy)*cell*fraction//1024
            sprites.append((bx+ox,by+oy,piece))
            for row in range(oy//cell,(oy+cell-1)//cell+1):
                for col in range(ox//cell,(ox+cell-1)//cell+1):
                    if 0<=row<8 and 0<=col<8:
                        moving.add(row*16+7-col if app.flipped else (7-row)*16+col)
    repaint=moving | self.motion_squares
    self.motion_squares=moving
    for row in range(8):
        for col in range(8):
            sq = (row*16+7-col) if app.flipped else ((7-row)*16+col)
            px,py=bx+col*cell,by+row*cell
            parity=(row+col)&1
            piece=(app.motion.board if app.motion else position.board)[sq]
            # Small integers avoid retaining 64 tuples on RAM-limited boards.
            state=(piece+6)|(16 if last and sq in last[:2] else 0)|(32 if sq==checked else 0)|(64 if sq in legal else 0)
            if not app.replay:
                state|=(128 if sq==app.selected else 0)|(256 if sq==app.cursor else 0)|(512 if sq in app.threats else 0)
            if full or sq in repaint or self.square_states.get(sq)!=state:
                self.square_states[sq]=state
                if self.assets.board:
                    d._bytearray(px,py,cell,cell,self.assets.square(parity,piece,cell))
                else:
                    self.rect(px,py,cell,cell,(0xFFFF if parity==0 else 0x7BEF) if self.monochrome else (0xD69A if parity==0 else 0x632C))
                    self.basic_piece(px,py,cell,piece)
                if last and sq in last[:2]: self.outline(px,py,cell,cell,0xE5A0 if not self.monochrome else 0)
                if sq==checked: self.outline(px+1,py+1,cell-2,cell-2,0xF800 if not self.monochrome else 0)
                if sq in legal:
                    if self.assets.board and app.options['board']==0 and not self.monochrome:
                        # A white center and black rim remain visible on both wood tones.
                        n=min(cell,max(5,cell//5))
                        mx,my=px+(cell-n)//2,py+(cell-n)//2
                        self.rect(mx,my,n,n,0)
                        if n>2: self.rect(mx+1,my+1,n-2,n-2,0xFFFF)
                    else:
                        n=max(2,cell//7); self.rect(px+(cell-n)//2,py+(cell-n)//2,n,n,accent)
                if not app.replay and sq==app.selected: self.outline(px+1,py+1,cell-2,cell-2,accent)
                if not app.replay and sq in app.threats:
                    color=0xF800 if not self.monochrome else 0
                    self.outline(px,py,cell,cell,color)
                    self.outline(px+2,py+2,cell-4,cell-4,color)
                if not app.replay and sq==app.cursor:
                    # A thick cyan band with black edges contrasts with every board.
                    bright=0xFFFF if self.monochrome else 0x07FF
                    colors=(0,bright,bright,0) if cell>=24 else (0,bright,0)
                    for inset,color in enumerate(colors[:(cell+1)//2]):
                        self.outline(px+inset,py+inset,cell-2*inset,cell-2*inset,color)

            self.target(px,py,cell,cell,('square',sq))
    for px,py,piece in sprites:
        self.moving_piece(px,py,cell,piece)
    if full and g['coordinates']:
        for i in range(8):
            f=7-i if app.flipped else i
            self.text(bx+i*cell+cell//2-2,by+cell*8+1,chr(97+f),muted,cell,0)
            rank=i+1 if app.flipped else 8-i
            self.text(bx-7,by+i*cell+(cell-self.footer_font_height)//2,str(rank),muted,7,0)
    if g['nw']:
        self.notation(app,game,g,fg,accent,muted)
    fy=y+h-g['footer']
    move_controls=self.touch and app.split and app.notation_focus
    labels=('VIEW','MENU','MOVES') if not app.replay else ('VIEW','MENU','PAUSE' if app.autoplay else 'PLAY')
    if app.low_memory:labels=('MOVES','MENU',('PAUSE' if app.autoplay else 'PLAY') if app.replay else 'SELECT')
    if move_controls: labels=('UP','DONE','DOWN')
    footer_key=(labels,move_controls,app.notation_focus,bool(app.replay and app.replay.moves))
    footer_dirty=full or footer_key!=self.footer_key
    self.footer_key=footer_key
    for i,label in enumerate(labels):
        cx=x+i*w//len(labels); cw=x+(i+1)*w//len(labels)-cx
        enabled=move_controls or not (app.replay and i==2 and not app.replay.moves)
        if footer_dirty:
            self.panel(cx,fy,cw,g['footer'])
            self.rect(cx,fy,cw,1,fg if self.monochrome else muted)
            if i: self.rect(cx,fy,1,g['footer'],fg if self.monochrome else muted)
            if self.keyboard and not move_controls:
                label=footer_hint(self.draw,label,cw-4)
            if not enabled: label='EMPTY'
            color=fg if self.monochrome else muted if not enabled else accent if i==2 and app.notation_focus else fg
            self.text(cx+max(2,(cw-self.draw.len(label,0))//2),fy+(g['footer']-self.footer_font_height)//2,label,color,cw-4,0)
        if enabled:
            action=(('scroll_moves',-1),'notation',('scroll_moves',1))[i] if move_controls else ('footer',i)
            self.target(cx,fy,cw,g['footer'],action)
    if not g['compact'] and not app.split:
        status=app.message or (game.reason+' '+game.result if game.result!='*' else 'Replay %d/%d'%(app.replay_index,len(game.moves)) if app.replay else 'Thinking...' if app.search else 'White to move' if position.turn==1 else 'Black to move')
        # Use the free space between clock strip and board, if present.
        if by-y-g['header']>=self.line:
            self.rect(x,y+g['header'],w,by-y-g['header'],bg)
            self.text(x+4,y+g['header']+2,status,fg,w-8)
    d.swap()


def moving_piece(self, x, y, cell, piece):
    if not self.assets.pieces:
        self.basic_piece(x,y,cell,piece)
        return
    key=(self.assets.revision,cell)
    if key!=self.sprite_cache_key:
        self.sprite_cache.clear(); self.sprite_cache_key=key
    runs=self.sprite_cache.get(piece)
    if runs is None:
        # At most two sprites are needed concurrently (castling).
        if len(self.sprite_cache)>=self.sprite_cache_limit: self.sprite_cache.clear()
        try:
            runs=[]
            index=(0 if piece>0 else 6)+abs(piece)-1
            pixels,mask=self.assets.pieces[index],self.assets.mask
            for yy in range(cell):
                sy=yy*32//cell
                start=None; data=None
                for xx in range(cell+1):
                    sx=xx*32//cell
                    opaque=xx<cell and mask[index*128+sy*4+sx//8] & (128>>(sx&7))
                    if opaque:
                        if start is None: start=xx; data=bytearray()
                        at=((yy*self.assets.piece_side//cell)*self.assets.piece_side+xx*self.assets.piece_side//cell)*2
                        data.append(pixels[at]); data.append(pixels[at+1])
                    elif start is not None:
                        runs.append((start,yy,data)); start=None
            self.sprite_cache[piece]=runs
        except MemoryError:
            runs=None
            self.sprite_cache.clear()
            self.moving_piece_uncached(x,y,cell,piece)
            return
    for left,top,data in runs:
        self.draw._bytearray(x+left,y+top,len(data)//2,1,data)


def moving_piece_uncached(self, x, y, cell, piece):
    if not self.assets.pieces:
        self.basic_piece(x,y,cell,piece)
        return
    index=(0 if piece>0 else 6)+abs(piece)-1
    pixels=self.assets.pieces[index]; mask=self.assets.mask
    # Transparent horizontal runs use native fills without a full-board buffer.
    for yy in range(cell):
        sy=yy*32//cell
        start=0; color=None
        for xx in range(cell+1):
            value=None
            if xx<cell:
                sx=xx*32//cell
                if mask[index*128+sy*4+sx//8] & (128>>(sx&7)):
                    at=((yy*self.assets.piece_side//cell)*self.assets.piece_side+xx*self.assets.piece_side//cell)*2
                    value=pixels[at]|(pixels[at+1]<<8)
            if value!=color:
                if color is not None: self.rect(x+start,y+yy,xx-start,1,color)
                start=xx; color=value


def notation(self, app, game, g, fg, accent, muted):
    x,y,w=g['nx'],g['y']+g['header'],g['nw']
    height=g['h']-g['header']-g['footer']
    self.panel(x,y,w,height)
    rows=max(1,height//self.line-1)
    current=app.replay_index-1 if app.replay else len(game.moves)-1
    start=max(0,current-rows+1) if app.notation_scroll<0 else app.notation_scroll
    self.text(x+3,y+2,'MOVES' + (' *' if app.notation_focus else ''),accent,w-6)
    for row in range(rows):
        index=start+row
        if index>=len(game.notation): break
        label='%d%s %s'%(index//2+1,'.' if index%2==0 else '..',game.notation[index])
        yy=y+(row+1)*self.line
        self.text(x+3,yy,label,accent if index==current else fg,w-6)
        self.target(x,yy,w,self.line,('notation',index))
