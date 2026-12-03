"""Responsive board, notation and menus using Picoware drawing primitives."""
from .art import Assets
from .basic import MASKS
from .rules import square_name


from .draw_helpers import layout, clock_label, footer_hint


class Renderer:
    def __init__(self, draw, rounded=False, monochrome=False, touch=False, keyboard=True):
        self.draw = draw
        self.rounded, self.monochrome = rounded, monochrome
        self.touch, self.keyboard = touch, keyboard
        self.assets = Assets()
        self.targets = []
        self.geometry = None
        self.board_key = None
        self.header_key = self.footer_key = self.menu_key = None
        self.menu_selected = None
        self.square_states = {}
        self.motion_squares = set()
        self.sprite_cache = {}
        self.sprite_cache_limit = 2
        self.board3d = None
        self.active_3d = False
        self.sprite_cache_key = None
        self.basic_cache = {}
        self.basic_cell = None
        self.panel_cache = {}
        self.panel_revision = None
        self.result_key = self.result_data = None
        self._view_module = None
        self._view_kind = None
        self.font = 1 if draw.size.x >= 240 and draw.size.y >= 240 else 0
        from picoware.system.font import Font
        f = Font()
        self.line = f.get_height(self.font) + 3
        self.footer_font_height = f.get_height(0)
        from .scene import BoardScene
        self.scene = BoardScene(draw, self.board_frame)

    def view_module(self, kind):
        if kind == self._view_kind: return self._view_module
        if self._view_kind and self.draw.size.y < 180:
            # SD bytecode occupies RAM. Keep only the visible view on small boards.
            import sys, gc
            import chess_game
            name = 'render_' + self._view_kind
            self._view_module = None
            self._view_kind = None
            sys.modules.pop('chess_game.' + name, None)
            if hasattr(chess_game, name): delattr(chess_game, name)
            gc.collect()
        if kind == 'board':
            from . import render_board as module
        else:
            from . import render_menu as module
        self._view_module = module
        self._view_kind = kind
        return module

    def text(self, x, y, text, color, width, font=None):
        d = self.draw
        font = self.font if font is None else font
        text = str(text)
        while text and d.len(text, font) > width: text = text[:-1]
        if text: d._text(int(x), int(y), text, color, font)

    def rect(self, x, y, w, h, color):
        if w > 0 and h > 0: self.draw._fill_rectangle(int(x),int(y),int(w),int(h),color)

    def outline(self, x, y, w, h, color):
        self.rect(x,y,w,1,color); self.rect(x,y+h-1,w,1,color)
        self.rect(x,y,1,h,color); self.rect(x+w-1,y,1,h,color)

    def target(self, x, y, w, h, action):
        if self.touch:self.targets.append((x,y,w,h,action))

    def hit(self, x, y):
        for left,top,w,h,action in reversed(self.targets):
            if left <= x < left+w and top <= y < top+h: return action
        if self.active_3d and self.board3d is not None: return self.board3d.hit(x,y)
        return None

    def colors(self):
        return (0, 0, 65535, 65535, 0x8410) if self.monochrome else self.assets.colors

    def panel(self, x, y, w, h, which=1):
        bg,panel,_,_,_ = self.colors()
        self.rect(x,y,w,h,panel if which else bg)
        # Tile a short RGB565 strip with native blits instead of per-pixel calls.
        if self.assets.ui:
            if self.panel_revision!=self.assets.revision:
                self.panel_cache.clear(); self.panel_revision=self.assets.revision
            height=min(3,h)
            for col in range(0,w,32):
                width=min(32,w-col);key=(which,width,height)
                data=self.panel_cache.get(key)
                if data is None:
                    data=bytearray()
                    for row in range(height):
                        at=which*192+row*64
                        data.extend(self.assets.ui[at:at+width*2])
                    if len(self.panel_cache)>=8: self.panel_cache.clear()
                    self.panel_cache[key]=data
                self.draw._bytearray(x+col,y,width,height,data)

    def basic_piece(self, x, y, cell, piece):
        if not piece: return
        if cell>255:
            self.basic_piece_uncached(x,y,cell,piece); return
        if self.basic_cell!=cell:
            self.basic_cache.clear(); self.basic_cell=cell
        kind=abs(piece)
        runs=self.basic_cache.get(kind)
        if runs is None:
            try:
                rows=[];mask=MASKS[kind-1]
                for py in range(cell):
                    row=0
                    for px in range(cell):
                        if mask[py*16//cell] & (1<<(15-px*16//cell)): row|=1<<px
                    rows.append(row)
                runs=bytearray()
                for layer in (0,1):
                    for py,row in enumerate(rows):
                        bits=row if layer else row|(row<<1)|(row>>1)|(rows[py-1] if py else 0)|(rows[py+1] if py+1<cell else 0)
                        start=None
                        for px in range(cell+1):
                            if px<cell and bits&(1<<px):
                                if start is None: start=px
                            elif start is not None:
                                runs.extend((start,py,px-start,layer));start=None
                self.basic_cache[kind]=runs
            except MemoryError:
                self.basic_cache.clear();self.basic_piece_uncached(x,y,cell,piece);return
        fill,edge=(0xFFFF,0) if piece>0 else (0,0xFFFF)
        for i in range(0,len(runs),4):
            self.rect(x+runs[i],y+runs[i+1],runs[i+2],1,fill if runs[i+3] else edge)

    def basic_piece_uncached(self, x, y, cell, piece):
        if not piece: return
        mask = MASKS[abs(piece)-1]
        fill,edge = (0xFFFF,0x0000) if piece>0 else (0x0000,0xFFFF)
        # Draw a one-pixel opposing outline, then the silhouette.
        pixels=[]
        for py in range(cell):
            sy=py*16//cell
            for px in range(cell):
                if mask[sy] & (1 << (15-px*16//cell)): pixels.append((px,py))
        for px,py in pixels:
            for dx,dy in ((-1,0),(1,0),(0,-1),(0,1)):
                if 0<=px+dx<cell and 0<=py+dy<cell: self.draw._pixel(x+px+dx,y+py+dy,edge)
        for px,py in pixels: self.draw._pixel(x+px,y+py,fill)

    def prepare(self, app):
        d=self.draw
        board_art=app.screen=='board' and (not app.options.get('view3d',False) or self.monochrome)
        if app.screen=='home':board_art=d.size.y>=240 and d.size.x>=200
        if not board_art and self.assets.board is not None:
            self.sprite_cache.clear(); self.basic_cache.clear()
            self.square_states.clear(); self.motion_squares.clear()
        if app.screen!='board': self.board_key=None; self.active_3d=False
        if app.screen!='end' or not app.options['assets']:
            self.result_key=self.result_data=None
        self.geometry=layout(int(d.size.x),int(d.size.y),app.split,self.rounded,self.touch)
        plain_network=app.low_memory and app.multiplayer and (app.screen.startswith('net') or app.multiplayer.session)
        enabled=app.options['assets'] and app.store.available and not self.monochrome and not plain_network
        if not enabled:self.panel_cache.clear()
        self.assets.load(app.store.storage,app.options,enabled,self.geometry['cell'],board_art,app.screen=='home')
        sprite_key=(self.assets.revision,self.geometry['cell'])
        if not self.assets.pieces or sprite_key!=self.sprite_cache_key:
            self.sprite_cache.clear();self.sprite_cache_key=sprite_key
        if self.assets.board is not None or self.basic_cell!=self.geometry['cell']:
            self.basic_cache.clear()
        self.targets=[]

    def release_3d(self):
        if self.board3d is None:return
        self.board3d.close();self.board3d=None
        # Closing the sprite engine clears the firmware callback context.
        self.reset_scene()

    def reset_scene(self):
        # Rebuild on next play, outside the native render callback.
        self.scene.close()
        from .scene import BoardScene
        self.scene=BoardScene(self.draw,self.board_frame)
        self.active_3d=False;self.board_key=None

    def release_board(self):
        if self.board3d is None and self.scene.engine is None:return
        self.release_3d()
        if self.scene.engine is not None:self.reset_scene()
        self.sprite_cache.clear();self.basic_cache.clear()
        self.square_states.clear();self.motion_squares.clear()

    def board(self, app):
        if not app.options.get('view3d',False) or self.monochrome:
            self.release_3d()
        self.scene.draw(app)

    def board_frame(self, app):
        return self.view_module('board').board_frame(self, app)

    def moving_piece(self, x, y, cell, piece):
        return self.view_module('board').moving_piece(self, x, y, cell, piece)

    def moving_piece_uncached(self, x, y, cell, piece):
        return self.view_module('board').moving_piece_uncached(self, x, y, cell, piece)

    def notation(self, app, game, g, fg, accent, muted):
        return self.view_module('board').notation(self, app, game, g, fg, accent, muted)

    def home(self, app):
        self.release_board()
        return self.view_module('menu').home(self, app)

    def menu(self, app, title, items, index):
        self.release_board()
        return self.view_module('menu').menu(self, app, title, items, index)

    def menu_navigation(self, x, y, w, h, first, rows, count, home=False):
        return self.view_module('menu').menu_navigation(self, x, y, w, h, first, rows, count, home)

    def result_image(self, app, x, y, side):
        return self.view_module('menu').result_image(self, app, x, y, side)
