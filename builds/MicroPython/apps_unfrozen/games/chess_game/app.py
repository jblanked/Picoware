"""PicoChess application controller; all game work remains on the UI thread."""
from .model import Game, TIME_LABELS, CAMERA_NAMES
from .storage import Store, SAVE_LABELS
from .rules import Position, square_name
try:
    from time import ticks_ms, ticks_diff
except ImportError:
    from time import monotonic
    def ticks_ms(): return int(monotonic()*1000)
    def ticks_diff(a,b): return a-b
from .draw_helpers import LABELS
from .motion import Motion
from .diagnostics import event as diagnostic_event
from picoware.system import buttons as B


class App:
    def __init__(self, vm):
        from picoware.system.boards import BOARD_ID, BOARD_HAS_SD, BOARD_HAS_TOUCH, BOARD_HAS_KEYBOARD, BOARD_CARDPUTER
        self.vm = vm
        self.low_memory = BOARD_ID == BOARD_CARDPUTER
        self.store = Store(vm.storage, bool(BOARD_HAS_SD), self.low_memory)
        from .sound import Sound
        self.sound = Sound(vm)
        self.options = self.store.preferences()
        self.view3d_available = not self.low_memory
        if not self.view3d_available:self.options['view3d']=False
        self.split = self.options['split']
        self.game = Game(self.options)
        self._resume_game=None
        self._resume_pending=self.store.has_resume(self.options['save'])
        if self.low_memory:
            from .render_compact import Renderer
        else:
            from .render import Renderer
        self.renderer = Renderer(vm.draw, BOARD_ID in (4, 5), BOARD_ID in (12, 17), bool(BOARD_HAS_TOUCH), bool(BOARD_HAS_KEYBOARD))
        self.multiplayer = None
        self.store.on_error = self.log_event
        self.screen, self.menu_index = 'home', 0
        self.menu_parents = {}
        self.started, self.closed = False, False
        self.save_pending = 0
        self.save_since = None
        self.exit_saved = False
        self.cursor, self.selected = 20, None
        self.destinations = ()
        self.rotation_mode=False
        self.camera_turn_ms=None;self.camera_turn_direction=0
        self.flipped = self.game.human == -1 and not self.game.mode
        self.notation_focus, self.notation_scroll = False, -1
        self.search = None
        self.motion = None
        self.cpu_settled_ms = None
        self.result_pending_ms = None
        self.replay = self.replay_position = None
        self.replay_id = None
        self.replay_index, self.autoplay = 0, False
        self.library_ids, self.library_page, self.library_games = [], 0, []
        self.pending = None
        self.message = ''
        self.move_notice = ''
        self.threats = ()
        self.last_ms = self.replay_ms = ticks_ms()
        self.touch_held = False
        self.dirty = True
        self.last_second = -1
        self.draw()

    @property
    def resume_game(self):
        if self._resume_pending:
            self._resume_pending=False
            self._resume_game=self.store.resume()
            if self._resume_game and not self._resume_game.save_mode(self.options['save']): self._resume_game=None
        return self._resume_game

    @resume_game.setter
    def resume_game(self,game):
        self._resume_game=game
        self._resume_pending=False

    def prepare_ai(self):
        if self.game.mode in (0,2):
            # Import before the game clock starts, not on the first CPU turn.
            from .ai import Search

    def date_game(self, game):
        try:
            from time import localtime
            t = localtime()
            if 2024 <= t[0] <= 2099: game.date = '%04d.%02d.%02d' % t[:3]
        except (ValueError, OSError): pass

    def log_event(self, stage, detail='', error=None):
        diagnostic_event(self,stage,detail,error)

    def queue_save(self):
        if self.save_since is None and self.game.save_mode(self.options['save']):
            self.save_since = ticks_ms()
            self.save_pending = 1

    def checkpoint(self, now):
        if self.save_since is not None and ticks_diff(now, self.save_since) >= 30000:
            self.save(archive=self.save_pending == 2, checkpoint=self.save_pending == 1)

    def save(self, archive=False, checkpoint=False):
        if not self.started: return True
        if not self.store.save(self.game, self.options['save'], archive, checkpoint):
            self.message = self.store.error
            self.dirty = True
            self.save_since = ticks_ms()
            self.save_pending = max(self.save_pending, 1 if checkpoint else 2)
            return False
        self.save_since = None
        self.save_pending = 0
        if self.low_memory and self.game.save_mode(self.options['save']):
            self.game.trim_undos()
        return True

    def pref(self):
        if self.store.available and not self.store.save_preferences(self.options): self.message = self.store.error

    def menu(self, screen, remember_parent=True):
        if remember_parent and screen in ('options', 'setup', 'library', 'confirm') and self.screen != screen:
            self.menu_parents[screen] = self.screen
        self.screen, self.menu_index = screen, 0
        self.rotation_mode=False
        self.dirty = True
        self.notation_focus = False

    def items(self):
        if self.screen == 'home':
            return [('Play', 'setup', True), ('Multiplayer', 'multiplayer', True),
                    ('Continue', 'continue', self.started or self._resume_pending or bool(self._resume_game)),
                    ('Previous games', 'library', self.store.available), ('Options', 'options', True),
                    ('Exit', 'exit', True)]
        if self.screen.startswith('net') and self.multiplayer: return self.multiplayer.items()
        from .app_items import items
        rows=items(self)
        if self.low_memory:
            hidden=('view','rotate3d')
            options=('view3d','camera3d','zoom3d','angle3d','assets','board','pieces','ui')
            rows=[row for row in rows if row[1] not in hidden and not (isinstance(row[1],tuple) and row[1][0]=='option' and row[1][1] in options)]
        return rows

    def release_setup(self):
        import sys, gc
        import chess_game
        for name in ('app_items', 'app_actions'):
            sys.modules.pop('chess_game.' + name, None)
            if hasattr(chess_game, name): delattr(chess_game, name)
        gc.collect()

    def title(self):
        if self.screen.startswith('net'): return {'net':'Multiplayer','net_wait':'Connection','net_games':'Nearby games' if self.multiplayer and self.multiplayer.kind=='BLE' else 'LAN games'}.get(self.screen,'Multiplayer')
        if self.screen=='end': return self.result_title()
        if self.screen=='promotion': return 'Promote pawn'
        if self.screen=='confirm':
            if isinstance(self.pending,tuple) and self.pending[0]=='delete': return 'Delete game '+self.pending[1]+'?'
            return {'start':'Replace current game?', 'resign':'Resign this game?', 'exit':'Exit without saving?'}[self.pending]
        if self.screen=='options': return 'PicoChess Options'
        if self.screen=='setup': return 'New game'
        if self.screen=='library': return 'Previous games %d/%d' % (self.library_page+1,max(1,(len(self.library_ids)+4)//5))
        if self.game.result!='*' and not self.replay: return self.game.reason+' '+self.game.result
        if self.screen=='game' and not self.replay: return 'Multiplayer game' if self.game.mode==3 else 'Game paused'
        return 'PicoChess Replay' if self.replay else 'PicoChess'

    def result_title(self):
        result=self.game.result
        if result=='1/2-1/2': return 'Draw'
        winner=1 if result=='1-0' else -1
        if self.game.mode in (1,2): return 'White wins' if winner==1 else 'Black wins'
        return 'You win!' if winner==self.game.human else 'You lose'

    def result_art(self):
        if self.game.result in ('*','1/2-1/2'): return None
        winner=1 if self.game.result=='1-0' else -1
        outcome='victory' if self.game.mode in (1,2) or winner==self.game.human else 'defeat'
        side=winner if self.game.mode in (1,2) else self.game.human
        return outcome+('_white' if side==1 else '_black')

    def draw(self):
        if self.screen in ('name','player_name','custom_time','net_address'): return
        if self.screen=='board': self.renderer.board(self)
        elif self.screen=='home': self.renderer.home(self)
        else: self.renderer.menu(self,self.title(),self.items(),self.menu_index)
        self.dirty = False

    def library(self):
        self.library_ids = self.store.identifiers()
        self.library_page = 0
        self.load_page()
        self.menu('library')
        if not self.library_ids: self.message='No saved games'

    def load_page(self):
        self.library_games = []
        for ident in self.library_ids[self.library_page*5:self.library_page*5+5]:
            try:
                row = self.library_row(ident, self.store.summary(ident))
            except MemoryError:
                # The archive can still be opened when more memory is available.
                row = (ident, ('replay', ident), True)
            self.library_games.append(row)

    @staticmethod
    def library_row(ident, summary):
        if summary is None: return (ident+' (damaged)', ('delete', ident), True)
        name, result, plies = summary
        return ('%s %s %d ply' % (name or ident, result, plies), ('replay', ident), True)

    def return_to_library(self, deleted=None):
        selection = 0
        if deleted is not None:
            self.replay = self.replay_position = None
            if deleted in self.library_ids:
                index = self.library_ids.index(deleted)
                del self.library_ids[index]
            else:
                self.library_ids = self.store.identifiers()
                index = 0
            self.library_page, selection = divmod(min(index, max(0, len(self.library_ids)-1)), 5)
            self.load_page()
        elif self.replay:
            selection = self.update_library_row(self.replay_id, self.replay)
        self.motion = self.replay = self.replay_position = None
        self.autoplay = False
        self.menu('library', remember_parent=False)
        self.menu_index = selection

    def update_library_row(self, ident, game):
        for index, row in enumerate(self.library_games):
            if row[1][1] == ident:
                summary = (game.name, game.result, len(game.moves)) if game else None
                self.library_games[index] = self.library_row(ident, summary)
                return index
        return 0

    def open_replay(self, ident):
        try:
            game = self.store.load(ident, replay=True)
        except MemoryError:
            self.message = 'Not enough memory to open game'
            return
        if game is None:
            self.menu_index = self.update_library_row(ident, None)
            self.message='Cannot read game'; return
        self.motion=None
        if self.low_memory:
            game.trim_undos()
            # Archive playback uses the validated result and never searches for moves.
            game.keys.clear()
        self.split=self.options['split']
        self.replay=game; self.replay_id=ident; self.replay_position=Position(); self.replay_index=0
        self.autoplay=False; self.notation_scroll=-1
        self.screen='replay_info'; self.menu_index=0
        self.message='%s  %s vs %s' % (game.date,game.players()[0],game.players()[1])

    def seek(self, index):
        if not self.replay: return
        index=max(0,min(len(self.replay.moves),index))
        self.motion=None
        if abs(index-self.replay_index)==1:
            move=self.replay.moves[min(index,self.replay_index)]
            self.motion=Motion(self.replay_position.board,move,index<self.replay_index)
        while self.replay_index<index:
            self.replay_position.push(self.replay.moves[self.replay_index])
            self.replay_index+=1
        first_undo = len(self.replay.moves) - len(self.replay.undos)
        if index < self.replay_index and index < first_undo:
            self.replay_position = self.replay.position_at(index)
            self.replay_index = index
        while self.replay_index>index:
            self.replay_index-=1
            self.replay_position.pop(self.replay.moves[self.replay_index], self.replay.undos[self.replay_index-first_undo])
        self.notation_scroll=-1
        if self.replay_index==len(self.replay.moves): self.autoplay=False
        self.dirty=True

    def cpu_turn(self):
        if self.game.mode==3:
            return bool(self.multiplayer and self.multiplayer.cpu_turn())
        return self.game.cpu_turn()

    def rotation_allowed(self):
        return bool(self.replay) or self.search is None or self.search.done

    def change_option(self, value, direction):
        if value in ('net_cpu','net_level'):
            if value=='net_cpu':self.multiplayer.cpu=not self.multiplayer.cpu
            else:self.multiplayer.level=(self.multiplayer.level+direction)%3
            self.search=None;self.selected=None;self.destinations=()
            self.clear_move_notice();self.dirty=True;return
        if value=='net_transport':
            kinds=('Wi-Fi','Internet','BLE')
            self.multiplayer.kind=kinds[(kinds.index(self.multiplayer.kind)+direction)%len(kinds)]
            self.message='Host or join a nearby game' if self.multiplayer.kind=='BLE' else 'Connect Wi-Fi in Picoware first'
            self.dirty=True;return
        if value=='view3d' and not self.view3d_available:return
        if value in ('angle3d','camera3d','zoom3d') and not self.rotation_allowed():return
        if value in ('assets','split','sound','splash','view3d'): self.options[value]=not self.options[value]
        elif value=='zoom3d': self.options[value]=max(70,min(130,self.options.get(value,100)+direction*10))
        elif value=='camera3d':
            self.options[value]=(self.options.get(value,0)+direction)%len(CAMERA_NAMES);self.options['angle3d']=0
        elif value=='angle3d': self.options[value]=(self.options[value]+direction*5)%360
        elif value=='human': self.options[value]=-self.options[value]
        elif value=='custom_minutes': self.options[value]=(self.options[value]-1+direction)%180+1
        else: self.options[value]=(self.options[value]+direction)%({'mode':3,'level':3,'white_level':3,'black_level':3,'time':len(TIME_LABELS)}.get(value,4))
        if value=='split': self.split=self.options['split']
        self.pref()
        if value=='save':
            if self.game.save_mode(self.options['save']): self.save(archive=bool(self.game.moves))
            else: self.message='No game history or resume saved'
        if value in ('assets','board','pieces','ui'): self.renderer.assets.key=None
        self.dirty=True

    def action(self, action):
        self.message=''
        if action=='multiplayer':
            self.release_setup()
            self.renderer.view_module('menu')
            if self.multiplayer is None:
                # Release direction frames before importing the network lobby.
                if self.renderer.board3d:self.renderer.board3d.close();self.renderer.board3d=None
                self.renderer.active_3d=False;self.renderer.board_key=None
                self.renderer.sprite_cache.clear();self.renderer.assets.clear()
                self.motion=None;self.search=None
                import gc
                gc.collect()
                from .multiplayer import Multiplayer
                self.multiplayer=Multiplayer(self)
            self.multiplayer.open();return
        if (isinstance(action,str) and action.startswith('net_')) or (isinstance(action,tuple) and action[0] in ('net_game','net_online_game')):
            if action in ('net_host','net_join'):self.release_setup()
            try:self.multiplayer.action(action)
            except (OSError,ValueError,MemoryError) as e:
                self.message=str(e);self.log_event('network-action',str(e),e)
            self.dirty=True;return
        if self.multiplayer and self.multiplayer.session and action in ('setup','start','undo','home','library'):
            self.message='Disconnect multiplayer first';self.dirty=True;return
        from .app_actions import action as handle
        result=handle(self, action)
        del handle
        if self.low_memory and self.screen=='board':self.release_setup()
        return result

    def new_game(self):
        if self.options['mode']==2 and not self.store.recheck():
            self.message='CPU games require SD for saving';return
        self.clear_move_notice()
        if self.resume_game and self.resume_game.save_mode(self.options['save']):
            if not self.store.save(self.resume_game,self.options['save'],True):
                self.message=self.store.error; return
        if self.game.moves and not self.save(True):
            self.message='Save failed; current game retained'; self.menu('game'); return
        self.pref(); self.split=self.options['split']; self.game=Game(self.options); self.prepare_ai(); self.date_game(self.game); self.started=True
        self.resume_game=None; self.replay=self.replay_position=None; self.search=None
        self.motion=None; self.cpu_settled_ms=None; self.result_pending_ms=None
        self.selected=None; self.destinations=(); self.cursor=20
        self.flipped=self.game.human==-1 and not self.game.mode
        self.notation_scroll=-1; self.autoplay=False
        self.screen='board'; self.last_ms=ticks_ms()
        if not self.save(): self.menu('game')

    def run_custom_time(self):
        kb=self.vm.keyboard
        if self.vm.button==B.BUTTON_ENTER:
            kb.is_save_pressed=True; running=True
        else: running=False if self.vm.button==B.BUTTON_ESCAPE else kb.run(force=self.dirty,max_characters=3)
        self.dirty=False
        if running and not kb.is_finished: return
        if running:
            text=kb.response.strip()
            if not text.isdigit() or not 1<=int(text)<=180:
                kb.title='Use 1-180 minutes';kb.is_save_pressed=False;self.dirty=True;return
            self.options['custom_minutes']=int(text);self.pref()
        kb.reset();self.screen=self.edit_parent;self.last_ms=ticks_ms();self.dirty=True;self.draw()

    def run_name(self):
        kb=self.vm.keyboard
        cancelled=self.vm.button==B.BUTTON_ESCAPE
        if self.vm.button==B.BUTTON_ENTER:
            kb.is_save_pressed=True; running=True
        else: running=False if cancelled else kb.run(force=self.dirty,max_characters=32)
        self.dirty=False
        if running and not kb.is_finished: return
        if running:
            name=''.join(c for c in kb.response.strip() if ord(c)>=32 and ord(c)!=127)[:32]
            if self.screen=='player_name':
                self.options[self.player_name_key]=name;self.pref()
            elif self.replay:
                if self.store.rename_game(self.replay_id,name,self.replay):
                    for game in (self.game,self._resume_game):
                        if game and game.game_id==self.replay_id: game.name=name
                    self.message='Name saved'
                else: self.message=self.store.error
            else:
                old=self.game.name; self.game.name=name
                if self.save(): self.message='Name saved' if self.game.save_mode(self.options['save']) else 'Name set; saving is off'
                else: self.game.name=old
        kb.reset(); self.screen=self.name_parent; self.last_ms=ticks_ms()
        self.renderer.board_key=None; self.dirty=True; self.draw()

    def clear_move_notice(self):
        self.move_notice = ''
        self.threats = ()

    def select(self):
        if self.game.mode==3:
            s=self.multiplayer.session if self.multiplayer else None
            if not s or not s.can_play():
                self.move_notice='Waiting for opponent' if s and s.ready else 'Multiplayer disconnected'
                self.dirty=True;return
        if self.motion or self.replay or self.game.result!='*': return
        p=self.game.position
        if self.cpu_turn(): return
        if self.selected is not None:
            choices=[m for m in p.legal() if m[0]==self.selected and m[1]==self.cursor]
            if choices:
                if choices[0][2]: self.promotion_to=self.cursor; self.menu('promotion')
                else: self.commit(choices[0])
                return
        if p.board[self.cursor]*p.turn>0:
            self.clear_move_notice()
            self.selected=self.cursor
            self.destinations=tuple(m[1] for m in p.legal() if m[0]==self.selected)
        else:
            self.threats=p.rejected_attackers(self.selected,self.cursor) if self.selected is not None else ()
            if self.threats:
                sq=self.threats[0]
                piece=('','pawn','knight','bishop','rook','queen','king')[abs(p.board[sq])]
                self.move_notice='King exposed: '+piece+' '+square_name(sq)
            else: self.move_notice='Select a legal destination'
        self.dirty=True

    def commit(self, move):
        if self.game.mode==3:
            if self.multiplayer and self.multiplayer.session:
                self.multiplayer.session.play(move)
                self.search=None
                self.selected=None;self.destinations=();self.screen='board';self.dirty=True
            return
        motion=Motion(self.game.position.board,move)
        if self.game.play(move):
            self.clear_move_notice()
            self.motion=motion
            self.selected=None; self.destinations=(); self.search=None
            self.notation_scroll=-1; self.screen='board'
            if self.game.result == '*':
                self.queue_save()
            elif not self.save(True):
                self.menu('game')
            self.last_ms=ticks_ms()
        self.dirty=True

    def turn_camera(self, direction):
        # Integrate angular speed, not key-repeat count. Keep fractional degrees
        # for the projector; no target queue or inertia after input stops.
        now=ticks_ms()
        elapsed=ticks_diff(now,self.camera_turn_ms) if self.camera_turn_ms is not None else 0
        if direction!=self.camera_turn_direction or elapsed<=0 or elapsed>250:
            step=0.75  # precise tap, also used after a pause or reversal
        else:
            step=elapsed*0.018  # 18 degrees/sec, including slower device frames
        self.options['angle3d']=(self.options['angle3d']+direction*step)%360
        self.camera_turn_ms=now;self.camera_turn_direction=direction

    def key(self, button):
        if button not in (B.BUTTON_LEFT,B.BUTTON_RIGHT):
            self.camera_turn_ms=None;self.camera_turn_direction=0
        if button in (B.BUTTON_TAB,B.BUTTON_N):
            if self.screen in ('board','game') and (self.started or self.replay):
                self.action('view' if button==B.BUTTON_TAB else 'toggle_notation')
            return
        if self.screen=='board' and self.renderer.active_3d:
            if button==B.BUTTON_F5:
                self.action('rotate3d');return
            if self.rotation_mode:
                if not self.rotation_allowed():
                    self.rotation_mode=False;self.dirty=True;return
                if button in (B.BUTTON_LEFT,B.BUTTON_RIGHT):
                    self.turn_camera(-1 if button==B.BUTTON_LEFT else 1)
                elif button in (B.BUTTON_PLUS,B.BUTTON_EQUAL,B.BUTTON_MINUS):
                    self.action(('zoom',-1 if button==B.BUTTON_MINUS else 1))
                elif button in (B.BUTTON_UP,B.BUTTON_DOWN):
                    self.action(('camera',-1 if button==B.BUTTON_UP else 1))
                elif button in (B.BUTTON_BACK,B.BUTTON_ESCAPE,B.BUTTON_ENTER,B.BUTTON_CENTER):self.rotation_mode=False
                self.dirty=True
                return
        if self.screen!='board':
            items=self.items()
            item=items[self.menu_index]
            if button in (B.BUTTON_LEFT,B.BUTTON_RIGHT) and isinstance(item[1],tuple) and item[1][0]=='option':
                if item[2]: self.change_option(item[1][1],-1 if button==B.BUTTON_LEFT else 1)
                self.dirty=True; return
            if button in (B.BUTTON_UP,B.BUTTON_LEFT): self.menu_index=(self.menu_index-1)%len(items)
            elif button in (B.BUTTON_DOWN,B.BUTTON_RIGHT): self.menu_index=(self.menu_index+1)%len(items)
            elif button in (B.BUTTON_CENTER,B.BUTTON_ENTER):
                item=items[self.menu_index]
                if item[2]: self.action(item[1])
                else: self.message='No game to continue' if item[1]=='continue' else 'Choose a save format in Options' if item[1]=='save' else 'SD / assets required'
            elif button in (B.BUTTON_BACK,B.BUTTON_ESCAPE,B.BUTTON_BACKSPACE): self.action('back')
            self.dirty=True; return
        if button in (B.BUTTON_BACK,B.BUTTON_ESCAPE,B.BUTTON_BACKSPACE):
            if self.notation_focus: self.notation_focus=False; self.notation_scroll=-1
            elif self.selected is not None: self.selected=None; self.destinations=(); self.clear_move_notice()
            else: self.menu('game')
        elif self.notation_focus:
            if button in (B.BUTTON_UP,B.BUTTON_DOWN):
                count=len((self.replay or self.game).moves)
                self.notation_scroll=max(0,min(max(0,count-1),self.notation_scroll+(1 if button==B.BUTTON_DOWN else -1)))
            elif button in (B.BUTTON_ENTER,B.BUTTON_CENTER): self.notation_focus=False; self.notation_scroll=-1
        elif self.replay:
            if button==B.BUTTON_LEFT: self.seek(self.replay_index-1)
            elif button==B.BUTTON_RIGHT: self.seek(self.replay_index+1)
            elif button==B.BUTTON_UP: self.seek(0)
            elif button==B.BUTTON_DOWN: self.seek(len(self.replay.moves))
            elif button in (B.BUTTON_ENTER,B.BUTTON_CENTER): self.action('autoplay')
        elif button in (B.BUTTON_UP,B.BUTTON_DOWN,B.BUTTON_LEFT,B.BUTTON_RIGHT):
            direction={B.BUTTON_UP:16,B.BUTTON_DOWN:-16,B.BUTTON_LEFT:-1,B.BUTTON_RIGHT:1}[button]
            target=self.cursor+(-direction if self.flipped else direction)
            if self.renderer.active_3d:
                dx,dy={B.BUTTON_UP:(0,-1),B.BUTTON_DOWN:(0,1),B.BUTTON_LEFT:(-1,0),B.BUTTON_RIGHT:(1,0)}[button]
                target=self.renderer.board3d.step(self.cursor,dx,dy)
            if not target&0x88: self.cursor=target
        elif button in (B.BUTTON_ENTER,B.BUTTON_CENTER): self.select()
        self.dirty=True

    def touch(self):
        inp=self.vm.input_manager
        if not getattr(inp,'has_touch_support',False): return False
        point=inp.point
        if not point or point==(0,0): self.touch_held=False; return False
        if self.touch_held: inp.reset(); return True
        self.touch_held=True
        inp.reset()
        if point:
            action=self.renderer.hit(int(point[0]),int(point[1]))
            if action: self.action(action)
        return True

    def camera_button(self, button):
        # Native Engine disables background keyboard polling on PicoCalc.
        # Consume accumulated direction repeats before the expensive draw, so
        # a held key requests one step per frame rather than future frames.
        if not (self.screen=='board' and self.rotation_mode and
                self.renderer.active_3d and self.rotation_allowed() and
                button in (B.BUTTON_LEFT,B.BUTTON_RIGHT)):
            return button
        started=ticks_ms()
        for _ in range(32):
            if ticks_diff(ticks_ms(),started)>=8: break
            latest=self.vm.input_manager.button
            if latest==-1: break
            button=latest
            if latest not in (B.BUTTON_LEFT,B.BUTTON_RIGHT):
                # Stop at the first command: never drain past a mode change.
                # These two keys normally belong to ViewManager.run(), which
                # has already read this frame's original direction key.
                if latest==B.BUTTON_HOME:
                    while self.vm._stack_depth>0:
                        last=self.vm._stack_depth==1
                        self.vm.back(should_clear=last,should_start=last)
                    return -1
                if latest==B.BUTTON_F1:
                    self.vm.draw.screenshot('screenshot%s.bmp'%self.vm.time.date)
                    return -1
                break
        return button

    def run(self):
        try:self.run_frame()
        except Exception as e:
            self.log_event('frame',str(e),e)
            raise

    def run_frame(self):
        now=ticks_ms(); elapsed=max(0,ticks_diff(now,self.last_ms)); self.last_ms=now
        if self.multiplayer:
            try:self.multiplayer.poll(now)
            except (OSError,ValueError,MemoryError) as e:
                self.message=str(e);self.dirty=True
                self.log_event('network-poll',str(e),e)
        self.checkpoint(now)
        if self.screen=='net_address':
            self.multiplayer.edit_address();return
        if self.screen in ('name','player_name'):
            self.run_name(); return
        if self.screen=='custom_time':
            self.run_custom_time(); return
        landed=False
        animating=self.motion is not None
        if self.screen=='board' and self.motion:
            if self.motion.advance(elapsed):
                self.motion=None
                landed=not self.replay
                self.cpu_settled_ms=now
                if not self.replay and self.game.result!='*': self.result_pending_ms=now
            self.dirty=True
        if self.screen=='board' and not self.replay and self.result_pending_ms is not None:
            if self.game.result=='*': self.result_pending_ms=None
            elif ticks_diff(now,self.result_pending_ms)>=1000:
                self.result_pending_ms=None
                self.menu('end')
        cpu_wait=self.cpu_settled_ms is not None and ticks_diff(now,self.cpu_settled_ms)<200
        if self.game.mode!=3 and self.screen=='board' and not self.replay and not animating and not (cpu_wait and self.game.cpu_turn()):
            clock_elapsed=elapsed
            if self.cpu_settled_ms is not None and self.game.cpu_turn():
                clock_elapsed=min(elapsed,max(0,ticks_diff(now,self.cpu_settled_ms)-200))
                self.cpu_settled_ms=None
            if self.game.tick(clock_elapsed): self.search=None; self.save(True); self.menu('end')
            elif clock_elapsed and self.game.time_control and self.game.result == '*':
                self.queue_save()
        if self.rotation_mode and not self.rotation_allowed():
            self.rotation_mode=False;self.dirty=True
        button=self.camera_button(self.vm.button)
        if button==-1 or not self.rotation_mode:
            self.camera_turn_ms=None;self.camera_turn_direction=0
        if self.closed: return
        if not self.touch() and button!=-1: self.key(button)
        if self.closed: return
        if self.screen=='board':
            if self.replay:
                if not self.motion and self.autoplay and ticks_diff(now,self.replay_ms)>=1000:
                    self.replay_ms=now; self.seek(self.replay_index+1)
            # Leave the settled board visible for 200 ms before CPU search.
            elif not animating and not cpu_wait and not self.motion and self.game.result=='*' and self.cpu_turn():
                if self.search is None:
                    from .ai import Search
                    self.rotation_mode=False
                    self.search=Search(self.game.position,self.multiplayer.level if self.game.mode==3 else self.game.ai_level(),self.game.keys); self.dirty=True
                move=self.search.step()
                if move is not None:
                    # Release the completed search before animation/history allocations.
                    self.search=None
                    # Account for this slice before accepting a move at the flag.
                    end=ticks_ms()
                    if self.game.mode==3:self.multiplayer.session.poll(end)
                    else:self.game.tick(max(0,ticks_diff(end,self.last_ms)))
                    self.last_ms=end
                    if self.game.result=='*': self.commit(move)
                    else: self.search=None; self.save(True); self.menu('end')
            second=(self.game.clocks[0]//1000,self.game.clocks[1]//1000)
            if second!=self.last_second: self.last_second=second; self.dirty=True
        if self.dirty: self.draw()
        # Start audio after the destination frame is on screen, for either side.
        if landed: self.sound.move(self.options['sound'])

    def close(self):
        self.closed=True
        if self.multiplayer:
            self.multiplayer.close()
            job=self.multiplayer.internet
            if job and not job.finished:
                from time import sleep_ms
                end=ticks_ms()
                while not job.finished and ticks_diff(ticks_ms(),end)<2000:
                    job.poll(ticks_ms());sleep_ms(10)
        if self.screen in ('name','player_name','custom_time','net_address'): self.vm.keyboard.reset()
        self.motion=None
        if not self.exit_saved: self.save()
        self.search=None
        self.sound.close()
        self.renderer.scene.close()
        if self.renderer.board3d:self.renderer.board3d.close()
        self.renderer.board3d=None
        self.renderer.sprite_cache.clear()
        self.renderer.assets.clear()
        self.renderer.result_data=None
