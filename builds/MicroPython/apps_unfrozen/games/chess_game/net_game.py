"""Host-authoritative chess session, independent of radio and rendering."""
from .model import Game, DEFAULTS
from .rules import parse_move, uci
from .net_channel import Channel, ticks_diff


def token():
    from os import urandom
    return ''.join('%02x'%n for n in urandom(8))


def name(value):
    if not isinstance(value,str) or len(value)>32 or any(ord(c)<32 or ord(c)==127 for c in value):
        raise ValueError('Invalid player name')
    return value


def clocks(value):
    if not isinstance(value,list) or len(value)!=2 or any(type(n) is not int or not 0<=n<=86400000 for n in value):
        raise ValueError('Invalid clocks')
    return value[:]


def move_token(value):
    if not isinstance(value,str) or len(value) not in (4,5) or value[0] not in 'abcdefgh' or value[2] not in 'abcdefgh' or value[1] not in '12345678' or value[3] not in '12345678' or (len(value)==5 and value[4] not in 'qrbn'):
        raise ValueError('Invalid move')
    return parse_move(value)


def stamp(game):
    # Stable across Python ports; built-in hash() is not a wire format.
    h=2166136261
    for b in game.keys[-1]:h=((h^b)*16777619)&0xffffffff
    return '%08x'%h


class Session:
    def __init__(self, link, host, game=None, player='Player'):
        self.host=host;self.game=game;self.player=name(player) or 'Player'
        self.identity=token();self.session=token() if host else ''
        self.peer=None;self.side=game.human if host else None
        self.on_error=None
        self.events=[];self.building=None;self.count=0;self.sync_index=None
        self.reconnect(link)

    def reconnect(self, link):
        self.channel=Channel(link);self.ready=False;self.failed=False;self.pending=False
        self.phase='hello';self.hello=False;self.started=None;self.connected_at=None;self.last=None;self.last_ping=None
        self.sync_index=None;self.building=None;self.status='Waiting for opponent' if self.host else 'Connecting'

    def close(self):
        self.channel.link.close();self.ready=False

    def fail(self, reason):
        if self.on_error:self.on_error('network',str(reason),reason if isinstance(reason,Exception) else None)
        self.ready=False;self.pending=False;self.failed=True;self.status=str(reason)
        self.channel.link.close();self.events.append(('pause',self.status))

    def poll(self, now):
        if self.failed:return
        if self.started is None:self.started=now
        try:
            # Only the host advances clocks. Menus do not grant extra time.
            elapsed=0 if self.last is None else max(0,ticks_diff(now,self.last))
            self.last=now
            if self.host and self.ready and self.game.tick(elapsed):
                self.channel.send(self.state('state'));self.events.append(('result',None))
            for message in self.channel.poll(now):self.receive(message)
            if self.channel.link.ready and not self.hello and not self.host:
                self.channel.send({'t':'hello','v':1,'peer':self.identity,'id':self.session,'name':self.player})
                self.hello=True;self.status='Synchronizing'
            if self.host and self.sync_index is not None and self.channel.idle:
                if self.sync_index<len(self.game.moves):
                    start=self.sync_index;end=min(start+4,len(self.game.moves))
                    self.channel.send({'t':'history','at':start,'m':[[uci(self.game.moves[i]),self.game.clock_history[i+1]] for i in range(start,end)]})
                    self.sync_index=end
                else:
                    self.channel.send(self.state('end'));self.sync_index=None
            if self.ready and self.channel.idle:
                # Timed games need a fresh authoritative clock on the guest display.
                interval = 1000 if self.host and self.game.time_control else getattr(self.channel.link, 'heartbeat_ms', 1000)
                if self.last_ping is None or ticks_diff(now, self.last_ping) >= interval:
                    self.channel.send(self.state('state') if self.host else {'t':'ping'})
                    self.last_ping = now
            if self.channel.link.ready:
                if self.connected_at is None:self.connected_at=now
                alive=self.channel.last_rx if self.channel.last_rx is not None else self.connected_at
                if ticks_diff(now,alive)>getattr(self.channel.link,'idle_timeout',20000):raise OSError('Connection lost; game paused')
        except (OSError,ValueError,TypeError,KeyError,IndexError,MemoryError) as e:
            self.fail(e)

    def state(self, kind):
        g=self.game
        return {'t':kind,'n':len(g.moves),'h':stamp(g),'c':g.clocks[:],'r':g.result,'why':g.reason}

    def receive(self, m):
        kind=m.get('t')
        if kind=='hello' and self.host and self.phase=='hello':
            peer=m.get('peer')
            if m.get('v')!=1:raise ValueError('Different multiplayer version')
            if not isinstance(peer,str) or len(peer)!=16:raise ValueError('Invalid peer')
            if self.peer is not None and (peer!=self.peer or m.get('id') not in ('',self.session)):raise ValueError('Waiting for original opponent')
            self.peer=peer;remote=name(m.get('name'))
            if self.side==1:self.game.black_name=remote
            else:self.game.white_name=remote
            g=self.game
            self.channel.send({'t':'begin','id':self.session,'side':-self.side,'time':g.time_control,'custom':g.custom_minutes,
                               'white':g.white_name,'black':g.black_name,'date':g.date,'name':g.name,'n':len(g.moves)})
            self.sync_index=0;self.phase='sync';self.status='Synchronizing'
        elif kind=='begin' and not self.host and self.phase=='hello':
            sid=m['id']
            if not isinstance(sid,str) or len(sid)!=16 or (self.session and sid!=self.session):raise ValueError('Different game')
            if m['side'] not in (-1,1) or type(m['time']) is not int or m['time'] not in range(7) or type(m['custom']) is not int or not 1<=m['custom']<=180:raise ValueError('Invalid game settings')
            if type(m['n']) is not int or not 0<=m['n']<=4096:raise ValueError('Invalid history length')
            options=DEFAULTS.copy();options.update({'mode':3,'human':m['side'],'time':m['time'],'custom_minutes':m['custom'],
                                                   'white_name':name(m['white']),'black_name':name(m['black'])})
            self.building=Game(options);self.building.date=name(m['date']);self.building.name=name(m['name'])
            if self.game:self.building.game_id=self.game.game_id
            self.side=m['side'];self.session=sid;self.count=m['n'];self.phase='sync'
        elif kind=='history' and not self.host and self.phase=='sync':
            if m['at']!=len(self.building.moves) or not isinstance(m['m'],list) or not 1<=len(m['m'])<=4:raise ValueError('History out of order')
            for entry in m['m']:
                if len(self.building.moves)>=self.count or not self.building.play(move_token(entry[0])):raise ValueError('Invalid history')
                self.building.clocks=clocks(entry[1]);self.building.clock_history[-1]=self.building.clocks[:]
        elif kind=='end' and not self.host and self.phase=='sync':
            if len(self.building.moves)!=self.count:raise ValueError('Incomplete history')
            self.accept_state(m,self.building)
            self.game=self.building;self.building=None;self.phase='ready'
            self.events.append(('sync',None));self.channel.send({'t':'ready','h':stamp(self.game)})
        elif kind=='ready' and self.host and self.phase=='sync' and self.sync_index is None:
            if m.get('h')!=stamp(self.game):raise ValueError('Position mismatch')
            self.channel.send({'t':'go'});self.phase='ready';self.ready=True;self.status='Connected'
            self.events.append(('sync',None))
        elif kind=='go' and not self.host and self.phase=='ready':
            self.ready=True;self.status='Connected';self.events.append(('connected',None))
        elif kind=='move' and self.host and self.ready:
            if m.get('n')!=len(self.game.moves) or m.get('h')!=stamp(self.game):raise ValueError('Position mismatch; reconnect')
            if self.game.position.turn==self.side or self.game.result!='*':raise ValueError('Move out of turn')
            self.apply(move_token(m['m']))
        elif kind=='played' and not self.host and self.ready:
            if m.get('n')!=len(self.game.moves)+1:raise ValueError('Move out of order')
            move=move_token(m['m']);board=self.game.position.board[:]
            if not self.game.play(move):raise ValueError('Illegal remote move')
            self.accept_state(m,self.game);self.game.clock_history[-1]=self.game.clocks[:]
            self.pending=False;self.events.append(('move',(board,move)))
        elif kind=='state' and not self.host and self.ready:
            before=self.game.result;self.accept_state(m,self.game)
            if self.game.result!=before:self.events.append(('result',None))
        elif kind=='resign' and self.host and self.ready:
            if self.game.result=='*':self.finish(-self.side)
        elif kind=='ping' and self.host and self.ready:pass
        else:raise ValueError('Unexpected multiplayer message')

    def accept_state(self, m, game):
        if m['n']!=len(game.moves) or m['h']!=stamp(game):raise ValueError('Position mismatch')
        if m['r'] not in ('*','1-0','0-1','1/2-1/2'):raise ValueError('Invalid result')
        if game.result!='*' and m['r']!=game.result:raise ValueError('Result mismatch')
        reason=name(m['why'])
        game.clocks=clocks(m['c']);game.result=m['r'];game.reason=reason

    def can_play(self):
        return self.ready and not self.pending and self.game.result=='*' and self.game.position.turn==self.side

    def play(self, move):
        if not self.can_play() or move not in self.game.position.legal():return False
        if self.host:self.apply(move)
        else:
            self.channel.send({'t':'move','n':len(self.game.moves),'h':stamp(self.game),'m':uci(move)});self.pending=True
        return True

    def apply(self, move):
        board=self.game.position.board[:]
        if not self.game.play(move):raise ValueError('Illegal move')
        message=self.state('played');message['m']=uci(move)
        self.channel.send(message);self.events.append(('move',(board,move)))

    def resign(self):
        if not self.ready or self.pending or self.game.result!='*':return
        if self.host:self.finish(self.side)
        else:self.channel.send({'t':'resign'});self.pending=True

    def finish(self, side):
        self.game.result='0-1' if side==1 else '1-0';self.game.reason='Resignation'
        self.channel.send(self.state('state'));self.events.append(('result',None))
