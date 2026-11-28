"""Offline menu actions loaded on demand."""
from .app import Game, TIME_LABELS, CAMERA_NAMES, SAVE_LABELS, LABELS, B, ticks_ms, ticks_diff, Position


def action(self, action):
    if isinstance(action,tuple):
        kind,value=action
        if kind=='option':
            if value=='custom_minutes': self.action('custom_time')
            else: self.change_option(value,1)
        elif kind=='zoom':
            if not self.rotation_allowed():return
            self.options['zoom3d']=max(70,min(130,self.options.get('zoom3d',100)+value*10))
        elif kind=='camera':
            if not self.rotation_allowed():return
            self.options['camera3d']=(self.options.get('camera3d',0)+value)%len(CAMERA_NAMES)
            self.options['angle3d']=0
        elif kind=='rotate':
            if not self.rotation_allowed():return
            self.options['angle3d']=(self.options['angle3d']+value*5)%360
        elif kind=='player_name':
            self.name_parent=self.screen;self.player_name_key=value
            kb=self.vm.keyboard;kb.reset();kb.title=('White' if value=='white_name' else 'Black')+' player / Enter: save'
            kb.response=self.options[value];self.screen='player_name'
        elif kind=='option_forward': self.change_option(value,1)
        elif kind=='option_back': self.change_option(value,-1)
        elif kind=='promote': self.commit((self.selected,self.promotion_to,value))
        elif kind=='replay': self.open_replay(value)
        elif kind=='delete':
            self.pending=('delete',value); self.menu('confirm'); self.menu_index=1
            self.message='Removes archive, PGN and TXT'
        elif kind=='square':
            if self.rotation_mode and self.renderer.active_3d:return
            if self.selected==value and not self.replay and not self.motion:
                self.selected=None; self.destinations=(); self.clear_move_notice()
            else:
                self.cursor=value; self.select()
        elif kind=='menu_page':
            self.menu_index=value
        elif kind=='scroll_moves':
            count=len((self.replay or self.game).moves)
            self.notation_scroll=max(0,min(max(0,count-1),self.notation_scroll+value))
        elif kind=='footer':
            self.action(('view','menu','autoplay' if self.replay else 'notation')[value])
        elif kind=='notation':
            if self.replay: self.seek(value+1)
            else: self.notation_focus=True
        elif kind=='menu':
            self.menu_index=value
            item=self.items()[value]
            if item[2]: self.action(item[1])
            else: self.message='Choose a save format in Options' if item[1]=='save' else 'Unavailable'
        elif kind=='back': self.action('back')
        self.dirty=True; return
    if action=='custom_time':
        self.edit_parent=self.screen
        kb=self.vm.keyboard;kb.reset();kb.title='Minutes (1-180)'
        kb.response=str(self.options['custom_minutes']);self.screen='custom_time'
    elif action=='name':
        self.name_parent=self.screen
        kb=self.vm.keyboard; kb.reset(); kb.title='Game name / Enter: save'
        kb.response=(self.replay or self.game).name
        self.screen='name'
    elif action=='home':
        self.menu('home')
    elif action=='continue':
        if self.started: self.screen='board'; self.last_ms=ticks_ms()
        elif self.resume_game: self.action('resume')
        else: self.message='No valid saved game available'; self.dirty=True
    elif action=='resume' and self.resume_game:
        self.game,self.resume_game=self.resume_game,None
        self.prepare_ai()
        self.started=True; self.split=self.options['split']
        self.screen='board'; self.last_ms=ticks_ms()
        self.flipped=self.game.human==-1 and self.game.mode in (0,3)
        if self.game.mode==3:self.message='Saved multiplayer game: review only'
    elif action in ('setup','options','menu'):
        self.menu('game' if action=='menu' else action)
    elif action=='board': self.screen='board'
    elif action=='back':
        if self.screen.startswith('net'):
            self.action('net_cancel_internet' if self.screen=='net_internet_games' else 'net_cancel_wifi' if self.screen=='net_games' else 'net_back' if self.screen=='net' else 'board' if self.multiplayer.session and self.multiplayer.session.game is self.game else 'net_leave');return
        if self.screen=='promotion': self.screen='board'
        elif self.screen=='replay_info': self.action('replay_library')
        elif self.screen in ('options','setup','library','confirm'):
            self.menu(self.menu_parents.get(self.screen,'game' if self.started or self.replay else 'home'), remember_parent=False)
        elif self.screen=='home': self.action('exit')
        else: self.screen='board'
    elif action=='start':
        if (self.game.moves and self.game.result=='*') or (self.resume_game and self.resume_game.result=='*'): self.pending='start'; self.menu('confirm')
        else: self.new_game()
    elif action=='confirmed':
        pending=self.pending; self.pending=None
        if isinstance(pending,tuple) and pending[0]=='delete':
            if self.store.delete(pending[1]):
                self.action('replay_library'); self.message='Deleted game '+pending[1]
            else:
                self.pending=pending; self.menu_index=1; self.message=self.store.error
        elif pending=='start': self.new_game()
        elif pending=='resign':
            if self.multiplayer and self.multiplayer.session:
                self.multiplayer.session.resign();self.screen='board';self.dirty=True;return
            self.game.resign(); self.search=None; self.motion=None; self.save(True); self.menu('end')
        elif pending=='exit': self.vm.back()
    elif action=='view':
        if not self.view3d_available:
            self.message='3D needs more memory on this device';self.dirty=True;return
        self.options['view3d']=not self.options['view3d'] and not self.renderer.monochrome
        self.notation_focus=False;self.rotation_mode=False
        if self.screen not in ('promotion','confirm'): self.screen='board'
    elif action=='toggle_notation':
        self.split=not self.split;self.notation_focus=False;self.notation_scroll=-1
        self.rotation_mode=False;self.screen='board'
    elif action=='rotate3d':
        if not self.rotation_allowed():return
        self.rotation_mode=not self.rotation_mode;self.notation_focus=False;self.screen='board'
    elif action=='flip': self.flipped=not self.flipped; self.screen='board'
    elif action=='notation':
        self.split=True
        self.notation_focus=not self.notation_focus; self.screen='board'
        self.notation_scroll=max(0,len((self.replay or self.game).moves)-5) if self.notation_focus else -1
    elif action=='undo':
        self.clear_move_notice()
        self.search=None; self.motion=None
        if self.game.undo() and self.game.cpu_turn(): self.game.undo()
        self.selected=None; self.destinations=(); self.save(); self.screen='board'
    elif action=='resign': self.pending='resign'; self.menu('confirm')
    elif action=='save':
        if (self.replay or self.game).save_mode(self.options['save']) and self.store.available:
            if self.save(True): self.message='Saved '+self.game.game_id+' ('+SAVE_LABELS[self.game.save_mode(self.options['save'])]+')'
        else: self.message='Choose a save format in Options'
    elif action=='library': self.library()
    elif action in ('page_back','page_next'):
        self.library_page+=1 if action=='page_next' else -1
        self.load_page(); self.menu_index=0
    elif action=='export_replay':
        if (self.replay or self.game).save_mode(self.options['save']) and self.store.available:
            if self.store.export(self.replay,self.options['save']): self.message='Exported '+self.replay.game_id
            else: self.message=self.store.error
    elif action=='replay_library':
        self.motion=None
        self.replay=self.replay_position=None; self.autoplay=False; self.library(returning=True)
    elif action=='close_replay':
        self.motion=None
        self.replay=self.replay_position=None; self.autoplay=False; self.notation_scroll=-1
        self.screen='board' if self.started else 'home'
    elif action in ('prev','next','first','last'):
        self.seek({'prev':self.replay_index-1,'next':self.replay_index+1,'first':0,'last':len(self.replay.moves)}[action])
        self.screen='board'
    elif action=='autoplay':
        if self.replay:
            if self.autoplay or not self.replay.moves: self.autoplay=False
            else:
                if self.replay_index==len(self.replay.moves): self.seek(0)
                self.autoplay=True
            self.replay_ms=ticks_ms(); self.screen='board'
    elif action=='recheck':
        self.store.recheck(); self.renderer.assets.key=None
        self.message='SD available' if self.store.available else self.store.error
    elif action=='exit':
        if self.game.save_mode(self.options['save']) and not self.save():
            self.pending='exit'; self.menu('confirm')
        else: self.vm.back()
    self.dirty=True
