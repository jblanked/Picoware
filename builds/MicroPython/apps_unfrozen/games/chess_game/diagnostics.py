"""Sparse SD diagnostics: no frame logging or retained traceback buffers."""
import gc
import os
import sys
from time import ticks_ms, ticks_diff

LIMIT = 16384
_last = None
_last_ms = 0


def event(app, stage, detail='', error=None):
    global _last, _last_ms
    try:
        now=ticks_ms()
        # Suppress repeating frame failures without retaining exception objects.
        key=(stage,str(detail)[:120],type(error).__name__ if error else '')
        if key==_last and ticks_diff(now,_last_ms)<10000:return
        _last=key;_last_ms=now
        free=gc.mem_free()
        storage=app.store.storage
        if not storage or not storage.active:return
        path=storage.vfs_prefix+'/picoware/picochess.log'
        try:size=os.stat(path)[6]
        except OSError:size=0
        if size>=LIMIT:
            try:os.remove(path+'.old')
            except OSError:pass
            os.rename(path,path+'.old')
        with open(path,'a') as log:
            log.write('\nms=%d free=%d stage=%s detail=%s\n'%(now,free,stage,key[1]))
            g=app.game
            log.write('screen=%s game=%s ply=%d mode=%d result=%s view3d=%s search=%s\n'%(
                app.screen,g.game_id,len(g.moves),g.mode,g.result,app.options.get('view3d',False),app.search is not None))
            mp=app.multiplayer
            if mp:
                log.write('transport=%s cpu=%s level=%d\n'%(mp.kind,mp.cpu,mp.level))
                s=mp.session
                if s:log.write('host=%s ready=%s failed=%s phase=%s\n'%(s.host,s.ready,s.failed,s.phase))
            if error is not None:sys.print_exception(error,log)
    except Exception:
        # A diagnostic must never replace the original error or break gameplay.
        pass
