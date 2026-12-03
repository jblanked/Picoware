"""SD persistence through Picoware Storage; no hard-coded VFS mount point."""
import json
from .model import Game, DEFAULTS, valid_name

ROOT = 'picoware/picochess'
GAMES = ROOT + '/games'
SAVE_LABELS = ('Nothing', 'TXT', 'PGN', 'PGN + TXT')


class Store:
    def __init__(self, storage, has_sd=True, compact=False):
        self.storage, self.has_sd = storage, has_sd
        self.compact = compact
        self.on_error = None
        self.available = False
        self.error = ''
        self.recheck()

    def recheck(self):
        self.available = bool(self.has_sd and self.storage and self.storage.active)
        self.error = '' if self.available else 'SD card unavailable' if self.has_sd else 'SD card required'
        return self.available

    def directories(self):
        for path in ('picoware', ROOT, GAMES):
            if not self.storage.exists(path) and not self.storage.mkdir(path):
                raise OSError('Cannot create ' + path)

    def replace(self, path):
        s=self.storage;temp=path+'.tmp';backup=path+'.bak'
        if s.exists(backup) and not s.remove(backup):raise OSError('Cannot rotate backup')
        if s.exists(path) and not s.rename(path,backup):raise OSError('Cannot back up '+path)
        if not s.rename(temp,path):
            if s.exists(backup):s.rename(backup,path)
            raise OSError('Cannot replace '+path)

    def atomic_stream(self, path, chunks):
        # Fixed-size write/readback buffers; never hold two complete files.
        temp=self.storage.vfs_prefix+'/'+path+'.tmp'
        with open(temp,'wb') as target:
            for block in blocks(chunks()):
                if target.write(block)!=len(block):raise OSError('Cannot write '+path)
        with open(temp,'rb') as source:
            for block in blocks(chunks()):
                if source.read(len(block))!=block:raise OSError('Cannot verify '+path)
            if source.read(1):raise OSError('Cannot verify '+path)
        self.replace(path)

    def atomic(self, path, text):
        self.atomic_stream(path,lambda:(text[i:i+128] for i in range(0,len(text),128)))

    def atomic_json(self, path, data):
        self.atomic_stream(path,lambda:json_chunks(data))

    def read_json(self, path, validate=None):
        for candidate in (path, path + '.bak'):
            try:
                if not self.storage.exists(candidate): continue
                with open(self.storage.vfs_prefix+'/'+candidate) as source:data=json.load(source)
                return validate(data) if validate else data
            except (ValueError, TypeError, KeyError, IndexError, OSError):
                pass
        return None

    def preferences(self):
        prefs = DEFAULTS.copy()
        if not self.available: return prefs
        data = self.read_json(ROOT + '/options.json')
        if not isinstance(data, dict): return prefs
        choices = {'zoom3d': range(70,131,10), 'camera3d': range(3), 'view3d': (False,True), 'splash': (False,True), 'sound': (False,True), 'save': range(4), 'assets': (False, True), 'board': range(4),
                   'pieces': range(4), 'ui': range(4), 'split': (False, True),
                   'mode': (0, 1, 2), 'white_level': range(3), 'black_level': range(3), 'human': (-1, 1), 'level': range(3), 'time': range(7), 'custom_minutes': range(1,181)}
        for k in prefs:
            if k in ('white_name', 'black_name'):
                value = data.get(k, '')
                if valid_name(value):
                    prefs[k] = value
            elif k=='angle3d':
                value=data.get(k)
                if isinstance(value,(int,float)) and 0<=value<360: prefs[k]=value
            elif data.get(k) in choices[k]: prefs[k] = data[k]
        return prefs

    def save_preferences(self, options):
        if not self.available: return False
        try:
            self.directories()
            self.atomic_json(ROOT + '/options.json', options)
            return True
        except OSError as e:
            self.error = str(e)
            return False

    def identifiers(self):
        if not self.available: return []
        # read_directory works on boards whose listdir implementation is absent.
        entries = self.storage.read_directory(GAMES)
        names = set()
        for entry in entries:
            name = entry['filename'].split('/')[-1]
            if any(name.endswith(suffix) for suffix in ('.json','.json.bak','.txt','.txt.bak','.pgn','.pgn.bak')):
                stem = name.split('.')[0]
                if len(stem) == 8 and stem.isdigit(): names.add(stem)
        return sorted(names, reverse=True)

    def allocate(self):
        ids = self.identifiers()
        active=self.read_json(ROOT + '/active.json')
        active_id=active.get('id') if isinstance(active,dict) else None
        maximum=int(ids[0]) if ids else 0
        if isinstance(active_id,str) and len(active_id)==8 and active_id.isdigit(): maximum=max(maximum,int(active_id))
        number = maximum + 1
        while number <= 99999999:
            ident = '%08d' % number
            if not any(self.storage.exists(GAMES + '/' + ident + suffix) for suffix in ('.json', '.json.bak', '.pgn', '.txt')):
                return ident
            number += 1
        raise OSError('Game ID limit reached')

    def save(self, game, mode, archive=False, checkpoint=False):
        mode = game.save_mode(mode)
        archive = archive or game.mode in (2, 3)
        # This gate precedes every directory/write/ID operation.
        if not mode: return True
        if not self.recheck(): return False
        try:
            self.directories()
            if game.game_id is None: game.game_id = self.allocate()
            self.atomic_stream(ROOT + '/active.json', game.record_chunks)
            if not checkpoint and (archive or game.result != '*' or self.storage.exists(GAMES + '/' + game.game_id + '.json')):
                base = GAMES + '/' + game.game_id
                self.atomic_stream(base + '.json', game.record_chunks)
                self.write_exports(game, mode)
            self.error = ''
            return True
        except (OSError, ValueError, MemoryError) as e:
            self.error = 'Save failed: ' + str(e)
            if self.on_error:self.on_error('save-error',self.error,e)
            return False

    def write_exports(self, game, mode):
        base = GAMES + '/' + game.game_id
        if mode in (1, 3): self.atomic_stream(base + '.txt', game.pgn_chunks)
        if mode in (2, 3): self.atomic_stream(base + '.pgn', game.pgn_chunks)

    def export(self, game, mode):
        mode = game.save_mode(mode)
        if not mode: return True
        if not self.recheck(): return False
        try:
            self.write_exports(game, mode)
            return True
        except (OSError, MemoryError) as e:
            self.error = 'Export failed: ' + str(e)
            return False

    def has_resume(self, preference):
        if not self.available: return False
        data=self.read_json(ROOT+'/active.json')
        return bool(isinstance(data,dict) and (preference or data.get('mode') in (2,3)))

    def restore(self, data):
        return Game.restore(data, self.compact)

    def resume(self):
        if self.available: return self.read_json(ROOT + '/active.json', self.restore)
        return None

    def summary(self, ident):
        base = GAMES + '/' + ident
        row = self.read_json(base + '.json', record_summary)
        if row is not None: return row
        return self.read_export(ident, summary=True)

    def load(self, ident, replay=False):
        if len(ident) != 8 or not ident.isdigit(): return None
        base=GAMES+'/'+ident
        restore = (lambda data: Game.restore(data, True, True)) if replay and self.compact else self.restore
        game=self.read_json(base+'.json',restore)
        if game is None: game=self.read_export(ident)
        if game is not None and replay:
            # Keep repetition checks during validation, not during playback.
            game.keys.clear()
            # Replay never mutates history pairs; share equal adjacent clocks.
            history=game.clock_history
            for i in range(1,len(history)):
                if history[i]==history[i-1]:history[i]=history[i-1]
        return game

    def read_export(self, ident, summary=False):
        base = GAMES + '/' + ident
        for suffix in ('.txt','.txt.bak','.pgn','.pgn.bak'):
            try:
                if not self.storage.exists(base+suffix): continue
                text = self.storage.read(base+suffix)
                if summary:
                    from .text_import import text_summary
                    return text_summary(text)
                game=Game.from_text(text)
                game.game_id=ident
                return game
            except (OSError,ValueError,TypeError,KeyError,IndexError): pass
        return None

    def delete(self, ident):
        """Remove an archive and its exports; keep the active resume game."""
        if not isinstance(ident, str) or len(ident) != 8 or not ident.isdigit():
            self.error = 'Invalid game ID'
            return False
        if not self.recheck(): return False
        base = GAMES + '/' + ident
        try:
            # Keep the archive discoverable until exports have been removed,
            # so a failed deletion can be retried from the library.
            for suffix in ('.pgn.tmp', '.pgn.bak', '.pgn',
                           '.txt.tmp', '.txt.bak', '.txt',
                           '.json.tmp', '.json.bak', '.json'):
                path = base + suffix
                if self.storage.exists(path) and not self.storage.remove(path):
                    raise OSError('Cannot remove ' + ident + suffix)
            self.error = ''
            return True
        except OSError as e:
            self.error = 'Delete failed: ' + str(e)
            return False

    def rename_game(self, ident, name, game=None):
        if not self.recheck(): return False
        if not valid_name(name):
            self.error = 'Invalid game name'
            return False
        original = None
        base = GAMES + '/' + ident
        try:
            if game is None: game = self.load(ident)
            if game is None or game.game_id not in (None, ident):
                self.error = 'Cannot read game'
                return False
            original = game.name
            game.name = name
            for extension in ('.pgn', '.txt'):
                if self.storage.exists(base + extension) or self.storage.exists(base + extension + '.bak'):
                    self.atomic_stream(base + extension, game.pgn_chunks)
            self.atomic_stream(base + '.json', game.record_chunks)
            active = self.read_json(ROOT + '/active.json')
            if isinstance(active, dict) and active.get('id') == ident:
                active['name'] = name
                self.atomic_json(ROOT + '/active.json', active)
            self.error = ''
            return True
        except (OSError, MemoryError) as e:
            if original is not None: game.name = original
            self.error = 'Rename failed: ' + str(e)
            return False


def record_summary(data):
    if not isinstance(data, dict) or data.get('version') != 1:
        raise ValueError('Invalid game record')
    name, result, moves = data.get('name', ''), data['result'], data['moves']
    if not valid_name(name) or result not in ('*', '1-0', '0-1', '1/2-1/2') or not isinstance(moves, list):
        raise ValueError('Invalid game summary')
    return name, result, len(moves)


def json_chunks(value):
    if isinstance(value,dict):
        yield '{'
        first=True
        for key,item in value.items():
            if not first:yield ','
            first=False
            yield json.dumps(key);yield ':'
            yield from json_chunks(item)
        yield '}'
    elif isinstance(value,(list,tuple)):
        yield '['
        for i,item in enumerate(value):
            if i:yield ','
            yield from json_chunks(item)
        yield ']'
    else:yield json.dumps(value)


def blocks(chunks):
    buffer=bytearray()
    for text in chunks:
        data=text.encode()
        offset=0
        while offset<len(data):
            count=min(256-len(buffer),len(data)-offset)
            buffer.extend(data[offset:offset+count]);offset+=count
            if len(buffer)==256:
                yield buffer
                buffer=bytearray()
    if buffer:yield buffer
