"""Load legacy text exports only when a game actually needs text recovery."""
from .model import Game, DEFAULTS, valid_name
from .rules import square_name, san


def export_fields(text):
    import json
    tags={}; tokens=[]
    for line in text.splitlines():
        line=line.strip()
        if not line: continue
        if line.startswith('['):
            if tokens or not line.endswith(']'): raise ValueError('Invalid text header')
            key,value=line[1:-1].split(' ',1)
            value=json.loads(value)
            if not isinstance(value,str): raise ValueError('Invalid text tag')
            tags[key]=value
        else: tokens.extend(line.split())
    if tags.get('SetUp','0')!='0' or 'FEN' in tags:
        raise ValueError('Custom starting positions are not supported')
    return tags, tokens


def text_summary(text):
    tags, tokens = export_fields(text)
    name = tags.get('Event', '')
    if not tokens or not valid_name(name):
        raise ValueError('Invalid text summary')
    result = tokens[-1]
    if result not in ('*','1-0','0-1','1/2-1/2') or tags.get('Result', result) != result:
        raise ValueError('Invalid text result')
    plies = sum(1 for token in tokens if not token.endswith('.')) - 1
    return name, result, plies


def from_text(text):
    """Replay PicoChess's SAN text exports without JSON or invented clocks."""
    tags, tokens = export_fields(text)
    options=DEFAULTS.copy();options['mode']=1;options['time']=0
    for tag,key,allowed in (('PicoChessMode','mode',(0,1,2,3)),
                            ('PicoChessHuman','human',(-1,1)),
                            ('PicoChessLevel','level',(0,1,2)),
                            ('PicoChessWhiteLevel','white_level',(0,1,2)),
                            ('PicoChessBlackLevel','black_level',(0,1,2))):
        if tag in tags:
            value=int(tags[tag])
            if value not in allowed: raise ValueError('Invalid text settings')
            options[key]=value
    game=Game(options)
    game.text_time_control=Game.text_clock(tags.get('TimeControl'))
    if tags.get('PicoChessFormat','1')!='1': raise ValueError('Unsupported text format')
    result=None
    for token in tokens:
        if result is not None: raise ValueError('Text after game result')
        if token.endswith('.') and token[:-1].isdigit():
            if game.position.turn!=1 or int(token[:-1])!=len(game.moves)//2+1:
                raise ValueError('Invalid move number')
            continue
        if token in ('*','1-0','0-1','1/2-1/2'):
            result=token; continue
        # Filter by destination before computing SAN (which checks legality).
        base=token.rstrip('+#')
        target=base.split('=')[0][-2:]
        matches=[]
        for move in game.position.legal():
            if base not in ('O-O','O-O-O') and square_name(move[1])!=target: continue
            if san(game.position,move)==token: matches.append(move)
        if len(matches)!=1 or not game.play(matches[0]):
            raise ValueError('Invalid text move: '+token)
    if result is None or tags.get('Result',result)!=result:
        raise ValueError('Missing or inconsistent result')
    if game.result!='*' and game.result!=result:
        raise ValueError('Result contradicts moves')
    game.result=result
    if result!='*' and not game.reason: game.reason='Result from text export'
    for tag,attr in (('Event','name'),('White','white_name'),('Black','black_name'),('Date','date')):
        value=tags.get(tag,getattr(game,attr))
        if len(value)>32 or any(ord(c)<32 or ord(c)==127 for c in value):
            raise ValueError('Invalid text metadata')
        setattr(game,attr,value)
    if 'PicoChessReason' in tags:
        reason=tags['PicoChessReason']
        if len(reason)>80 or any(ord(c)<32 for c in reason): raise ValueError('Invalid reason')
        game.reason=reason
    ident=tags.get('PicoChessID')
    if ident and (len(ident)!=8 or not ident.isdigit()): raise ValueError('Invalid text ID')
    game.game_id=ident or None
    return game

