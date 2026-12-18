"""Shared layout and labels without loading artwork or a renderer."""
LABELS = ('Wood', 'Stone', 'Simple Dark', 'Simple Light')

def footer_hint(draw,label,width,rotation=False):
    key={'VIEW':'Tab','MENU':'Esc','MOVES':'N','SELECT':'Enter','PLAY':'Enter','PAUSE':'Enter',
         'ZOOM-':'-','ZOOM+':'+','CAMERA':'F5','PRESET':'Up/Dn','DONE':'F5' if rotation else 'Enter','<':'Left','>':'Right'}.get(label,'')
    if not key:return label
    if label in ('ZOOM-','ZOOM+'):
        hint=key+' Zoom'
        return hint if draw.len(hint,0)<=width else key
    hint=key if label in ('<','>') else key+' '+label[0]+label[1:].lower()
    return hint if draw.len(hint,0)<=width else key


def layout(width, height, split, rounded=False, touch=False):
    if rounded:
        safe = int(min(width, height) * 0.70)
        x, y, width, height = (width-safe)//2, (height-safe)//2, safe, safe
    else: x, y = 0, 0
    compact = height < 180
    header, footer, margin = (10, 12 if height>=100 else 10, 0) if compact else (24, 16, 8)
    if touch: footer=max(footer,36)
    notation = max(48, width // 3) if split else 0
    coordinate_h = 9 if not compact or (width >= 160 and height >= 120) else 0
    vertical_margin = 0 if compact else 2
    cell = max(3, min((width - notation - margin*2)//8, (height-header-footer-coordinate_h-vertical_margin*2)//8))
    size = cell * 8
    board_width = width - notation
    bx = x + max(0, (board_width-size)//2)
    by = y + header + max(0, (height-header-footer-coordinate_h-size)//2)
    return {'x':x,'y':y,'w':width,'h':height,'bx':bx,'by':by,'cell':cell,
            'size':size,'nx':x+board_width,'nw':notation,'header':header,'footer':footer,
            'compact':compact,'coordinates':bool(coordinate_h)}


def clock_label(ms, timed):
    if not timed: return '--:--'
    seconds = (ms + 999)//1000
    return '%d:%02d' % (seconds//60, seconds%60)
