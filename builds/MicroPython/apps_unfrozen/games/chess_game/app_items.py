"""Offline menu definitions loaded on demand."""
from .app import Game, TIME_LABELS, CAMERA_NAMES, SAVE_LABELS, LABELS, B, ticks_ms, ticks_diff, Position


def items(self):
    sd = self.store.available
    if self.screen == 'home':
        return [('Play', 'setup', True), ('Multiplayer', 'multiplayer', True),
                ('Continue', 'continue', self.started or self._resume_pending or bool(self._resume_game)),
                ('Previous games', 'library', sd), ('Options', 'options', True),
                ('Exit', 'exit', True)]
    if self.screen.startswith('net') and self.multiplayer: return self.multiplayer.items()
    if self.screen == 'setup':
        o=self.options
        rows=[('Players: '+('Computer','Local two-player','CPU vs CPU')[o['mode']],('option','mode'),True)]
        levels=('Easy','Medium','Hard')
        if o['mode']==2:
            rows.extend([('White CPU: '+levels[o['white_level']],('option','white_level'),True),
                         ('Black CPU: '+levels[o['black_level']],('option','black_level'),True)])
        else:
            if o['mode']==0:
                rows.extend([('Your side: '+('White' if o['human']==1 else 'Black'),('option','human'),True),
                             ('Computer: '+levels[o['level']],('option','level'),True)])
            for side,key in ((1,'white_name'),(-1,'black_name')):
                if o['mode']==1 or o['human']==side:
                    label='White' if side==1 else 'Black'
                    rows.append((label+' name: '+(o[key] or label),('player_name',key),True))
        rows.append(('Clock: '+TIME_LABELS[o['time']],('option','time'),True))
        if o['time']==6: rows.append(('Custom minutes: '+str(o['custom_minutes']),('option','custom_minutes'),True))
        if o['mode']==2: rows.append(('Auto-save: PGN + history' if sd else 'CPU games require SD','info',False))
        return rows+[('Start game','start',sd or o['mode']!=2),('Back','back',True)]
    if self.screen == 'end':
        if self.multiplayer and self.multiplayer.session:
            return [('Review board','board',True),('Save game now','save',sd),('Disconnect','net_leave',True)]
        return [('Review board','board',True),('Play again','setup',True),('Main menu','home',True)]
    if self.screen == 'options':
        o=self.options
        reason='SD card unavailable' if self.store.has_sd else 'SD card required'
        return [('Board view: '+('3D' if o['view3d'] else '2D'),('option','view3d'),self.view3d_available and not self.renderer.monochrome),
                ('3D camera: '+CAMERA_NAMES[o.get('camera3d',0)],('option','camera3d'),o['view3d'] and self.rotation_allowed()),
                ('3D zoom: '+str(o.get('zoom3d',100))+'%',('option','zoom3d'),o['view3d'] and self.rotation_allowed()),
                ('3D rotation: '+str(round(o['angle3d'],1))+' deg',('option','angle3d'),o['view3d'] and self.rotation_allowed()),
                ('Startup splash: '+('On' if o['splash'] else 'Off'),('option','splash'),True),
                ('Default view: '+('Board + moves' if o['split'] else 'Board'),('option','split'),True),
                ('Save games: '+(SAVE_LABELS[o['save']] if sd else reason),('option','save'),sd),
                ('Graphics: '+('Basic (fallback)' if self.renderer.assets.error else 'Assets' if o['assets'] and sd else 'Basic'),('option','assets'),sd),
                ('Board: '+LABELS[o['board']],('option','board'),sd and o['assets']),
                ('Pieces: '+LABELS[o['pieces']],('option','pieces'),sd and o['assets']),
                ('UI: '+LABELS[o['ui']],('option','ui'),sd and o['assets']),
                ('Sound: '+('On' if o['sound'] else 'Off'),('option','sound'),self.sound.available),
                ('Recheck SD / assets','recheck',True),('Back','back',True)]
    if self.screen == 'confirm':
        return [('Yes', 'confirmed', True), ('Cancel', 'back', True)]
    if self.screen == 'promotion':
        return [(name,('promote',kind),True) for name,kind in (('Queen',5),('Rook',4),('Bishop',3),('Knight',2))]+[('Cancel','back',True)]
    if self.screen == 'replay_info':
        g=self.replay
        return [('View replay','board',True), ('Name: '+(g.name or 'Unnamed'),'name',sd), ('Date: '+g.date,'info',False),
                ('White: '+g.players()[0],'info',False),('Black: '+g.players()[1],'info',False),
                ('Result: '+g.result,'info',False),('Moves: '+str(len(g.moves))+' ply','info',False),
                ('Export again','export_replay',sd and bool((self.replay or self.game).save_mode(self.options['save']))),
                ('Delete game',('delete',self.replay_id),sd),
                ('Back to library','replay_library',True)]
    if self.screen == 'library':
        rows=[]
        for ident,game in self.library_games:
            label=((game.name or ident)+' '+game.result+' '+str(len(game.moves))+' ply') if game else ident+' (damaged)'
            rows.append((label,('replay' if game else 'delete',ident),True))
        rows.extend([('Previous page','page_back',self.library_page>0),
                     ('Next page','page_next',(self.library_page+1)*5<len(self.library_ids)),('Back','back',True)])
        return rows
    if self.replay:
        return [('Return to replay','board',True),('Previous move','prev',True),('Next move','next',True),
                ('Start position','first',True),('Final position','last',True),
                ('Pause replay' if self.autoplay else 'Autoplay','autoplay',bool(self.replay.moves)),
                ('2D / 3D (Tab)','view',not self.renderer.monochrome),('Flip board','flip',True),('Camera (F5)', 'rotate3d',self.options['view3d'] and self.rotation_allowed()),
                ('Notation panel (N)','toggle_notation',True),('Close replay','close_replay',True)]
    if self.multiplayer and self.multiplayer.session:
        s=self.multiplayer.session
        return self.multiplayer.player_items()+[('Return to board','board',True),('2D / 3D (Tab)','view',not self.renderer.monochrome),
                ('Notation panel (N)','toggle_notation',True),('Flip board','flip',True),
                ('Camera (F5)','rotate3d',self.options['view3d']),('Options','options',True),
                ('Name: '+(self.game.name or 'Unnamed'),'name',True),('Save game now','save',sd),
                ('Connection','multiplayer',True),('Resign','resign',s.ready and self.game.result=='*'),
                ('Disconnect','net_leave',True)]
    return [('Return to board','board',True),('2D / 3D (Tab)','view',not self.renderer.monochrome),
            ('Notation panel (N)','toggle_notation',True),('Flip board','flip',True),('Camera (F5)', 'rotate3d',self.options['view3d'] and self.rotation_allowed()),
            ('Undo','undo',bool(self.game.moves)),('Options','options',True),
            ('Name: '+(self.game.name or 'Unnamed'),'name',True),
            ('Save game now','save',sd and bool((self.replay or self.game).save_mode(self.options['save']))),
            ('Previous games','library',sd),('New game','setup',True),
            ('Resign','resign',self.game.result=='*'),('Main menu','home',True)]
