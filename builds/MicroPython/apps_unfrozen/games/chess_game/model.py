"""Game history, clocks and portable notation. No hardware dependencies."""
from .rules import Position, parse_move, uci, san, square_name, SQUARES, KING

TIME_CONTROLS = ((0, 0), (180, 2), (300, 0), (600, 0), (900, 10), (3600, 0), (0, 0))
TIME_LABELS = ('Untimed', '3+2', '5+0', '10+0', '15+10', '60 min', 'Custom')
CAMERA_NAMES = ('Classic', 'Battle', 'High')
DEFAULTS = {'zoom3d': 100, 'camera3d': 0, 'angle3d': 0, 'view3d': False, 'splash': True, 'sound': True, 'save': 0, 'assets': True, 'board': 0, 'pieces': 0, 'ui': 2,
            'split': False, 'mode': 0, 'human': 1, 'level': 0, 'time': 0, 'custom_minutes': 15, 'white_name': '', 'black_name': '', 'white_level': 0, 'black_level': 0}


def valid_name(value):
    return isinstance(value, str) and len(value) <= 32 and all(ord(c) >= 32 and ord(c) != 127 for c in value)


class Game:
    def __init__(self, options=None):
        options = options or DEFAULTS
        self.position = Position()
        self.moves, self.notation, self.undos = [], [], []
        self.keys = [self.position.key()]
        self.time_control = options['time']
        seconds, self.increment = TIME_CONTROLS[self.time_control]
        self.custom_minutes = options.get('custom_minutes', 15)
        if self.time_control == 6: seconds = self.custom_minutes * 60
        self.initial_seconds = seconds
        self.clocks = [seconds * 1000, seconds * 1000]
        self.clock_history = [self.clocks[:]]
        self.mode, self.human, self.level = options['mode'], options['human'], options['level']
        self.result, self.reason = '*', ''
        self.white_level = options.get('white_level', self.level)
        self.black_level = options.get('black_level', self.level)
        self.game_id = None
        self.date = '????.??.??'
        self.name = ''
        self.text_time_control = None
        self.white_name = options.get('white_name', '')
        self.black_name = options.get('black_name', '')

    def save_mode(self, preference):
        if self.mode==3:return 3
        return (3 if preference in (1, 3) else 2) if self.mode == 2 else preference

    def cpu_turn(self):
        return self.mode == 2 or (self.mode == 0 and self.position.turn != self.human)

    def ai_level(self):
        if self.mode == 2:
            return self.white_level if self.position.turn == 1 else self.black_level
        return self.level

    def play(self, move, restoring=False):
        if self.result != '*' or move not in self.position.legal(): return False
        label = san(self.position, move)
        side = 0 if self.position.turn == 1 else 1
        self.undos.append(self.position.push(move))
        self.notation.append(label)
        if self.time_control: self.clocks[side] += self.increment * 1000
        if not restoring:
            self.moves.append(move)
            self.clock_history.append(self.clocks[:])
        self.keys.append(self.position.key())
        self.result, self.reason = self.position.outcome(self.keys)
        return True

    def tick(self, elapsed):
        if not self.time_control or self.result != '*': return False
        side = 0 if self.position.turn == 1 else 1
        self.clocks[side] = max(0, self.clocks[side] - elapsed)
        if self.clocks[side] == 0:
            opponent = -self.position.turn
            bare = not any(self.position.board[s] * opponent > 0 and abs(self.position.board[s]) != KING for s in SQUARES)
            self.result = '1/2-1/2' if bare else '0-1' if side == 0 else '1-0'
            self.reason = 'Time expired'
            return True
        return False

    def trim_undos(self):
        # The verified SD record already holds the moves needed to rebuild these.
        if len(self.undos) > 16:
            self.undos = self.undos[-16:]

    def position_at(self, count, recent=None):
        position = Position()
        for i in range(count):
            undo = position.push(self.moves[i])
            if recent is not None and i >= count - 16:
                recent.append(undo)
        return position

    def undo(self):
        if not self.moves: return False
        if not self.undos:
            self.position_at(len(self.moves), self.undos)
        self.position.pop(self.moves.pop(), self.undos.pop())
        self.notation.pop()
        self.keys.pop()
        self.clock_history.pop()
        self.clocks = self.clock_history[-1][:]
        self.result, self.reason = '*', ''
        return True

    def resign(self):
        side = self.human if self.mode in (0, 3) else self.position.turn
        self.result = '0-1' if side == 1 else '1-0'
        self.reason = 'Resignation'

    def record(self):
        return {'version': 1, 'text_time_control': self.text_time_control, 'id': self.game_id, 'date': self.date, 'name': self.name,
                'white_name': self.white_name, 'black_name': self.black_name,
                'white_level': self.white_level, 'black_level': self.black_level,
                'moves': [uci(m) for m in self.moves], 'clocks': self.clocks,
                'history': self.clock_history, 'result': self.result, 'reason': self.reason,
                'mode': self.mode, 'human': self.human, 'level': self.level, 'time': self.time_control, 'custom_minutes': self.custom_minutes}

    def record_chunks(self):
        # Stream fields directly: no record dictionary or copied move list.
        import json
        from .storage import json_chunks
        yield '{'
        for i,key in enumerate(('version','text_time_control','id','date','name','white_name','black_name',
                                'white_level','black_level','moves','clocks','history','result','reason',
                                'mode','human','level','time','custom_minutes')):
            if i:yield ','
            yield json.dumps(key);yield ':'
            if key=='moves':
                yield '['
                for n,move in enumerate(self.moves):
                    if n:yield ','
                    yield json.dumps(uci(move))
                yield ']'
            else:
                value=1 if key=='version' else self.game_id if key=='id' else self.clock_history if key=='history' else self.time_control if key=='time' else getattr(self,key)
                yield from json_chunks(value)
        yield '}'

    @staticmethod
    def restore(data, compact=False, replay=False):
        if not isinstance(data, dict): raise ValueError('Invalid game record')
        if data.get('version') != 1: raise ValueError('Unsupported game version')
        for key, allowed in (('mode', (0, 1, 2, 3)), ('human', (-1, 1)), ('level', (0, 1, 2)), ('time', tuple(range(len(TIME_CONTROLS))))):
            if data.get(key) not in allowed: raise ValueError('Invalid game settings')
        for key in ('white_level', 'black_level'):
            if data.get(key, data['level']) not in (0, 1, 2): raise ValueError('Invalid AI level')
        custom = data.get('custom_minutes', 15)
        if not isinstance(custom, int) or not 1 <= custom <= 180: raise ValueError('Invalid custom time')
        for key in ('white_name', 'black_name'):
            value = data.get(key, '')
            if not valid_name(value):
                raise ValueError('Invalid player name')
        g = Game(data)
        moves, history = data['moves'], data['history']
        if len(history) != len(moves) + 1: raise ValueError('Invalid clock history')
        for i in range(len(history) + 1):
            pair = history[i] if i < len(history) else data['clocks']
            if len(pair) != 2 or any(not isinstance(v, int) or v < 0 for v in pair): raise ValueError('Invalid clocks')
        # The SD reader owns its decoded lists. Reuse their backing arrays on
        # Cardputer. The public default leaves the caller's record independent.
        g.moves = moves if compact and isinstance(moves, list) else list(moves)
        g.clock_history = history if compact else [pair[:] for pair in history]
        for i, token in enumerate(moves):
            if not isinstance(token, str) or len(token) not in (4, 5):
                raise ValueError('Invalid move history')
            move = parse_move(token)
            if replay and g.position.halfmove == 0:
                # A pawn move or capture makes earlier positions unreachable.
                g.keys = g.keys[-1:]
            if not g.play(move, restoring=True):
                raise ValueError('Invalid move history')
            g.moves[i] = move
            if compact and len(g.undos) == 32:
                g.trim_undos()
        if compact: g.trim_undos()
        if data['result'] not in ('*', '1-0', '0-1', '1/2-1/2'): raise ValueError('Invalid result')
        if g.result != '*' and data['result'] != g.result:
            raise ValueError('Result contradicts move history')
        if not isinstance(data.get('date', ''), str) or not isinstance(data.get('reason', ''), str):
            raise ValueError('Invalid game metadata')
        ident = data.get('id')
        if ident is not None and (not isinstance(ident, str) or len(ident) != 8 or not ident.isdigit()):
            raise ValueError('Invalid game ID')
        name = data.get('name', '')
        if not valid_name(name):
            raise ValueError('Invalid game name')
        g.text_time_control=Game.text_clock(data.get('text_time_control'))
        g.name = name
        g.game_id, g.date = ident, data.get('date', '????.??.??')
        g.clocks = data['clocks'][:]
        g.result, g.reason = data['result'], data.get('reason', '')
        return g

    @staticmethod
    def text_clock(value):
        if value is None: return None
        if not isinstance(value,str) or len(value)>24: raise ValueError('Invalid time control')
        if value!='-':
            parts=value.split('+')
            if len(parts)!=2 or not all(part.isdigit() for part in parts): raise ValueError('Invalid time control')
        return value

    @staticmethod
    def from_text(text):
        from .text_import import from_text
        return from_text(text)

    def players(self):
        names = [self.white_name or 'White', self.black_name or 'Black']
        if self.mode == 2:
            return ['PicoChess AI ' + ('Easy', 'Medium', 'Hard')[level] for level in (self.white_level, self.black_level)]
        if not self.mode:
            names[1 if self.human == 1 else 0] = 'PicoChess AI ' + ('Easy', 'Medium', 'Hard')[self.level]
        return names

    def pgn(self):
        return ''.join(self.pgn_chunks())

    def pgn_chunks(self):
        white, black = self.players()
        seconds, inc = self.initial_seconds, self.increment
        tags = [('Event', self.name or 'Casual Game'), ('Site', 'PicoChess'), ('Date', self.date),
                ('Round', '-'), ('White', white), ('Black', black), ('Result', self.result),
                ('TimeControl', self.text_time_control or ('%d+%d' % (seconds, inc) if seconds else '-')),
                ('PicoChessFormat', '1'), ('PicoChessID', self.game_id or ''),
                ('PicoChessMode', self.mode), ('PicoChessHuman', self.human),
                ('PicoChessLevel', self.level), ('PicoChessWhiteLevel', self.white_level),
                ('PicoChessBlackLevel', self.black_level), ('PicoChessReason', self.reason)]
        for k,v in tags:
            yield '[%s "%s"]\n' % (k,str(v).replace('\\','\\\\').replace('"','\\"').replace('\n',' '))
        yield '\n'
        line=''
        for i in range(len(self.notation)+1):
            tokens=(self.result,) if i==len(self.notation) else ((str(i//2+1)+'.',self.notation[i]) if i%2==0 else (self.notation[i],))
            for token in tokens:
                if line and len(line)+len(token)+1>78:
                    yield line+'\n';line=''
                line+=(' ' if line else '')+token
        yield line+'\n\n'
