"""Multiplayer lobby and App integration; networking remains on the UI thread."""
from .net_game import Session
from .model import Game, TIME_LABELS
from .motion import Motion
from picoware.system import buttons as B


class Multiplayer:
    def __init__(self, app):
        self.app=app;self.kind='Wi-Fi';self.host=True;self.address=''
        self.cpu=False;self.level=app.options['level'];self.discovery=None;self.discovery_revision=-1
        self.link=None;self.session=None;self.save_pending=0;self.internet=None
        self.status='Host or join a game'

    def player_items(self):
        return [('Your player: '+('CPU' if self.cpu else 'Human'),('option','net_cpu'),True),
                ('CPU level: '+('Easy','Medium','Hard')[self.level],('option','net_level'),self.cpu)]

    def cpu_turn(self):
        return bool(self.cpu and self.session and self.session.can_play())

    def items(self):
        a=self.app
        if a.screen=='net_internet_games':
            games=self.internet.games if self.internet and self.internet.games is not None else []
            rows=[(g[1]+' / '+g[2],('net_online_game',i),True) for i,g in enumerate(games)]
            if not rows:rows=[('No open games' if self.internet and self.internet.finished else 'Fetching games...','info',False)]
            return rows+[('Refresh','net_scan_internet',not self.internet or self.internet.finished),('Back','net_cancel_internet',True)]
        if a.screen=='net_games':
            games=self.discovery.games if self.discovery else []
            rows=[(g[1]+' / '+g[2]+('' if self.kind=='BLE' else ' / '+('White' if g[3]==1 else 'Black')),('net_game',i),True) for i,g in enumerate(games)]
            if not rows:rows=[('No nearby games' if self.kind=='BLE' and self.discovery and self.discovery.finished else 'Searching for open games...','info',False)]
            if self.kind=='BLE':return rows+[('Refresh','net_scan_ble',True),('Back','net_cancel_wifi',True)]
            return rows+[('Enter host IP','net_manual',True),('Refresh','net_scan_wifi',True),('Back','net_cancel_wifi',True)]
        if a.screen=='net_wait':
            s=self.session;failed=s and s.failed
            return [(self.status,'info',False),
                    ('Reconnect','net_retry',bool(failed)),
                    ('Return to board','board',bool(s and s.game is a.game and a.started)),
                    ('Disconnect','net_leave',True)]
        has_wifi=bool(getattr(a.vm,'has_wifi',False))
        has_ble=bool(getattr(a.vm,'has_bluetooth',False))
        available=has_ble if self.kind=='BLE' else has_wifi
        rows=[('Connection: '+self.kind,('option','net_transport'),has_wifi or has_ble),
              ('Your name: '+(a.options['white_name'] or 'Player'),('player_name','white_name'),True),
              ('Host plays: '+('White' if a.options['human']==1 else 'Black'),('option','human'),True),
              ('Clock: '+TIME_LABELS[a.options['time']],('option','time'),True)]
        if a.options['time']==6:rows.append(('Minutes: '+str(a.options['custom_minutes']),('option','custom_minutes'),True))
        rows.extend(self.player_items())
        rows.extend([('Auto-save: PGN + TXT' if a.store.available else 'Multiplayer requires SD','info',False),
                     ('Host game','net_host',available and a.store.available),('Join game','net_join',available and a.store.available),('Back','net_back',True)])
        return rows

    def open(self):
        a=self.app
        if self.session:a.menu('net_wait');return
        a.menu('net');a.message='Host or join a nearby game' if self.kind=='BLE' else 'Connect Wi-Fi in Picoware first'

    def action(self, action):
        a=self.app
        if action=='net_scan_ble':self.scan_ble();return
        if action=='net_scan_internet':self.scan_internet();return
        if action=='net_cancel_internet':
            if self.internet:self.internet.close()
            a.menu('net');return
        if isinstance(action,tuple) and action[0]=='net_online_game':
            if self.internet and self.internet.games and action[1]<len(self.internet.games):
                self.address=self.internet.games[action[1]][0];self.start(False)
            return
        if isinstance(action,tuple) and action[0]=='net_game':
            if self.discovery and action[1]<len(self.discovery.games):
                self.address=self.discovery.games[action[1]][0]
                self.discovery.close();self.discovery=None;self.start(False)
            return
        if action=='net_cancel_wifi':
            if self.discovery:self.discovery.close();self.discovery=None
            a.menu('net');return
        if action=='net_scan_wifi':self.scan_wifi();return
        if action=='net_manual':
            if self.discovery:self.discovery.close();self.discovery=None
            kb=a.vm.keyboard;kb.reset();kb.title='Host IPv4 address';kb.response=self.address
            a.screen='net_address';a.dirty=True;return
        if action=='net_back':a.menu('home');return
        if action=='net_leave':
            if self.session and self.session.game and a.started:
                if not a.save(True):return
            self.close();a.screen='home';a.menu_index=0;a.message='Disconnected; game saved' if a.started else ''
            return
        if action=='net_retry':
            self.start(self.host,True);return
        if action in ('net_host','net_join'):
            # Archive existing work before a new multiplayer session can replace it.
            if a.resume_game and not a.store.save(a.resume_game,a.options['save'],True):
                a.message=a.store.error;return
            if a.started and not a.save(True):return
            if self.kind in ('Wi-Fi','Internet'):
                wifi=a.vm.wifi
                if not wifi or not wifi.is_connected():a.message='Connect Wi-Fi in Picoware first';return
            self.host=action=='net_host'
            if self.host:self.start(True)
            elif self.kind=='Internet':self.scan_internet()
            elif self.kind=='BLE':self.scan_ble()
            else:
                self.scan_wifi()

    def edit_address(self):
        a=self.app;kb=a.vm.keyboard
        if a.vm.button==B.BUTTON_ENTER:kb.is_save_pressed=True;running=True
        else:running=False if a.vm.button==B.BUTTON_ESCAPE else kb.run(force=a.dirty,max_characters=15)
        a.dirty=False
        if running and not kb.is_finished:return
        if running:
            from .net_wifi import ipv4
            try:self.address=ipv4(kb.response)
            except ValueError:
                kb.title='Use four numbers: 192.168.1.2';kb.is_save_pressed=False;a.dirty=True;return
        kb.reset();a.menu('net')
        if running:self.start(False)

    def bluetooth(self):
        a=self.app
        from sys import platform
        if platform=='esp32' and a.low_memory and getattr(a.vm,'_bluetooth',None) is None:
            import gc, esp32
            gc.collect()
            # Native BLE startup needs about 62 KiB on Cardputer's current
            # firmware. Reject before the native allocator can reset the board.
            free=sum(heap[1] for heap in esp32.idf_heap_info(esp32.HEAP_DATA))
            if free<70*1024:raise OSError('Not enough RAM for BLE')
        return a.vm.bluetooth

    def scan_ble(self):
        from .net_ble import Discovery
        if self.discovery:self.discovery.close();self.discovery=None
        try:
            self.discovery=Discovery(self.bluetooth());self.discovery_revision=-1
            self.app.menu('net_games')
        except (OSError,ValueError,MemoryError) as e:
            self.app.message=str(e);self.app.dirty=True

    def scan_wifi(self):
        from .net_lobby import Lobby
        if self.discovery:self.discovery.close()
        self.discovery=Lobby();self.discovery_revision=-1
        self.app.menu('net_games')

    def internet_link(self, *args, **kwargs):
        """Select the relay transport that fits this board's native memory."""
        from .net_internet import InternetLink
        kwargs['secure']=not self.app.low_memory
        return InternetLink(self.app.vm,*args,**kwargs)

    def scan_internet(self):
        """Fetch public PicoChess games without blocking the menu."""
        if self.internet and not self.internet.finished:
            self.app.message='Please wait for server cleanup';return
        self.internet=self.internet_link('list')
        self.app.menu('net_internet_games')

    def start(self, host, retry=False):
        a=self.app;link=None
        old=self.internet
        if self.kind=='Internet' and old and not old.finished:
            old.close();a.message='Please wait for server cleanup';a.dirty=True;return
        try:
            if self.discovery:self.discovery.close();self.discovery=None
            if self.link:self.link.close();self.link=None
            if self.kind=='Internet':
                if not a.vm.wifi or not a.vm.wifi.is_connected():raise OSError('Wi-Fi disconnected')
                room=old.room if retry and old else ('' if host else self.address)
                player=old.player if retry and old else ''
                clock=TIME_LABELS[a.options['time']]
                if a.options['time']==6:clock=str(a.options['custom_minutes'])+' min'
                link=self.internet_link('host' if host else 'join',room,player,{'name':a.options['white_name'] or 'Player','clock':clock},reconnect=retry)
                self.internet=link
                self.status='Opening internet game' if host else 'Joining internet game'
            elif self.kind=='Wi-Fi':
                from .net_wifi import WiFiLink
                if not a.vm.wifi or not a.vm.wifi.is_connected():raise OSError('Wi-Fi disconnected')
                link=WiFiLink(host,self.address)
                self.status=('Host IP: '+a.vm.wifi.device_ip) if host else 'Connecting to '+self.address
            elif self.kind=='BLE':
                from .net_ble import BLELink
                link=BLELink(self.bluetooth(),host,self.address)
                self.status='Waiting via BLE' if host else 'Connecting via BLE'
            else:
                raise ValueError('Unknown connection type')
            if retry:self.session.reconnect(link)
            else:
                game=None
                if host:
                    options=a.options.copy();options['mode']=3
                    local=options['white_name'] or 'Player'
                    options['white_name']=local if options['human']==1 else ''
                    options['black_name']=local if options['human']==-1 else ''
                    game=Game(options)
                    try:
                        from time import localtime
                        t=localtime()
                        if 2024<=t[0]<=2099:game.date='%04d.%02d.%02d'%t[:3]
                    except (ValueError,OSError):pass
                self.session=Session(link,host,game,a.options['white_name'] or 'Player')
            if host and not retry and self.kind=='Wi-Fi':
                from .net_lobby import Lobby
                import json
                clock=TIME_LABELS[a.options['time']]
                if a.options['time']==6:clock=str(a.options['custom_minutes'])+' min'
                try:self.discovery=Lobby(json.dumps({'v':1,'host':a.options['white_name'] or 'Player','clock':clock,'side':-self.session.side}).encode())
                except (OSError,MemoryError) as e:
                    a.log_event('discovery-start',str(e),e)
                    self.status+=' (manual IP)'
            self.session.on_error=a.log_event
            self.host=host;self.link=link;a.menu('net_wait');a.message=self.status
        except (OSError,ValueError,MemoryError) as e:
            if link:link.close()
            if self.session:self.session.fail(e)
            a.message=str(e);self.status=str(e);a.dirty=True
            a.log_event('network-start',str(e),e)

    def poll(self, now):
        a=self.app
        if self.internet and not self.session:
            job=self.internet
            if a.screen=='net_internet_games' or job.closed:
                try:job.poll(now)
                except (OSError,ValueError) as e:
                    a.message=str(e);a.dirty=True;job.close()
                if job.finished and not getattr(job,'shown',False):
                    job.shown=True;a.dirty=True
            if job.finished and job.cleanup_error:
                a.log_event('internet-cleanup',job.cleanup_error);job.cleanup_error=None
        if self.discovery:
            if self.session and (self.session.failed or self.session.channel.link.ready):
                self.discovery.close();self.discovery=None
            else:
                try:self.discovery.poll(now)
                except (OSError,ValueError) as e:
                    a.log_event('discovery',str(e),e)
                    self.discovery.close();self.discovery=None
                    a.message='Bluetooth scan failed' if self.kind=='BLE' else 'Discovery unavailable; enter host IP';a.dirty=True
                if self.discovery and self.discovery.revision!=self.discovery_revision:
                    self.discovery_revision=self.discovery.revision;a.menu_index=0;a.dirty=True
        if not self.session:return
        s=self.session
        if s.failed and self.internet and self.internet.closed:self.internet.poll(now)
        s.poll(now)
        if self.kind=='Internet' and self.link and self.link.connected and not self.link.ready:
            if self.status!='Waiting via Internet':
                self.status='Waiting via Internet';a.message=self.status;a.dirty=True
        # Send/acknowledge the move and finish its animation before touching SD.
        # Keep a recovery snapshot per move; full exports happen at explicit
        # save, disconnect, app exit, and game end.
        if self.save_pending and not a.motion and not s.events and (s.failed or (s.ready and s.channel.idle)):
            full=self.save_pending==2
            if a.store.save(a.game,a.options['save'],full,checkpoint=not full):
                self.save_pending=0
            else:
                a.message=a.store.error;a.dirty=True
                a.log_event('checkpoint',a.store.error)
                self.save_pending=0  # Retry through explicit Save, not every frame.

        for kind,value in s.events:
            if kind=='sync':
                a.game=s.game;a.started=True;a.resume_game=None;a.replay=a.replay_position=None
                a.search=None;a.motion=None;a.selected=None;a.destinations=();a.clear_move_notice()
                # Draw the synchronized board before loading/starting the AI.
                a.cpu_settled_ms=now;a.result_pending_ms=None
                a.flipped=s.side==-1;a.split=a.options['split'];a.notation_scroll=-1
                a.screen='board';a.message='';self.save_pending=1;a.log_event('synchronized')
                if a.game.result!='*':a.result_pending_ms=now
            elif kind=='connected':
                a.message='';a.log_event('connected')
            elif kind=='move':
                a.selected=None;a.destinations=();a.clear_move_notice();a.notation_scroll=-1
                if a.screen=='board':a.motion=Motion(value[0],value[1])
                else:
                    a.motion=None
                    if a.game.result!='*':a.result_pending_ms=now
                self.save_pending=2 if a.game.result!='*' else max(1,self.save_pending)
            elif kind=='result':
                self.save_pending=2;a.result_pending_ms=now
            elif kind=='pause':
                a.motion=None
                self.status='Paused: '+value;a.message=self.status
                if a.screen=='net_address':a.vm.keyboard.reset()
                a.menu('net_wait')
            a.dirty=True
        s.events=[]
        if s.ready:self.status='Connected via '+self.kind

    def close(self):
        self.app.search=None
        if self.internet:self.internet.close()
        if self.discovery:self.discovery.close();self.discovery=None
        if self.session:self.session.close()
        elif self.link:self.link.close()
        self.session=None;self.link=None;self.save_pending=0
