"""Cooperative Picoware internet lobby and WebSocket relay."""
import socket
import select
import json
from .net_channel import ticks_diff

HOST = 'www.jblanked.com'
API = '/picoware/api/picochess/'


class InternetLink:
    """Use bounded nonblocking I/O, with TLS on boards that have enough RAM."""
    # Full SD exports can take over ten seconds on PicoCalc. Keep the live
    # session recoverable during an explicit save without slowing normal sends.
    ack_timeout=15000
    idle_timeout=60000
    def __init__(self, vm, action, room='', player='', metadata=None, reconnect=False, secure=True):
        """Begin a lobby operation; poll drives every network step."""
        from .net_game import token
        if room and (len(room)>100 or any(c not in '0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_' for c in room)):
            raise ValueError('Invalid internet game')
        self.secure=secure;self.raw=None
        self.host=action=='host';self.action=action;self.room=room
        self.player=player or token();self.metadata=metadata or {};self.reconnect=reconnect
        self.tx=bytearray();self.rx=[];self.buffer=bytearray();self.fragment=bytearray();self.fragment_kind=0
        self.ready=self.connected=self.closed=self.finished=False
        self.error=self.cleanup_error=None;self.games=None
        self.sock=None;self.poller=select.poll();self.started=None;self.stage='';self.tcp=False
        self.address=socket.getaddrinfo(HOST,443 if secure else 80,0,socket.SOCK_STREAM)[0][-1]
        if action=='list':self.request('list','lobbies/2/8/')
        elif room:self.join()
        else:
            self.metadata['v']=1;self.metadata['host']=self.player
            self.request('create','lobby/create/',{'max_players':2,'data':self.metadata})

    def disconnect(self):
        """Release the current socket without altering game identity."""
        if self.sock:
            try:self.poller.unregister(self.sock)
            except (OSError,KeyError):pass
            self.sock.close();self.sock=None
        if self.raw:
            self.raw.close();self.raw=None
        self.tcp=False;self.connected=False;self.ready=False

    def open(self, stage, data):
        """Queue a new nonblocking TCP connection and request bytes."""
        self.disconnect();self.stage=stage;self.started=None;self.buffer=bytearray();self.tx=bytearray(data)
        self.sock=socket.socket();self.sock.setblocking(False)
        try:self.sock.connect(self.address)
        except OSError as e:
            if e.args[0] not in (11,115,119):self.disconnect();raise
        self.poller.register(self.sock,select.POLLOUT)

    def request(self, stage, path, payload=None):
        """Queue a bounded lobby GET or POST request."""
        body=json.dumps(payload).encode() if payload is not None else b''
        header=('%s %s%s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\nContent-Type: application/json\r\nContent-Length: %d\r\n\r\n'%('POST' if payload is not None else 'GET',API,path,HOST,len(body))).encode()
        self.open(stage,header+body)

    def join(self):
        """Register this player's id in the selected lobby."""
        self.request('join','lobby/join/',{'lobby_id':self.room,'player_id':self.player})

    def upgrade(self):
        """Start the WebSocket upgrade after lobby membership is confirmed."""
        from os import urandom
        from binascii import b2a_base64
        from hashlib import sha1
        key=b2a_base64(urandom(16)).strip()
        self.accept=b2a_base64(sha1(key+b'258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest()).strip()
        data=b'GET /ws/picoware/picochess/'+self.room.encode()+b'/ HTTP/1.1\r\nHost: '+HOST.encode()+b'\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: '+key+b'\r\n\r\n'
        self.open('upgrade',data)

    def response(self):
        """Consume a complete HTTP response and advance the lobby operation."""
        end=self.buffer.find(b'\r\n\r\n')
        if end<0:
            if len(self.buffer)>2048:raise ValueError('Server headers too large')
            return
        lines=bytes(self.buffer[:end]).split(b'\r\n');status=int(lines[0].split()[1]);headers={}
        for line in lines[1:]:
            key,value=line.split(b':',1);headers[key.lower()]=value.strip()
        if self.stage=='upgrade':
            if status!=101 or headers.get(b'sec-websocket-accept')!=self.accept:raise OSError('Relay handshake failed')
            self.buffer=self.buffer[end+4:];self.stage='relay';self.connected=True;self.ready=not self.host
            self.fragment=bytearray();self.fragment_kind=0;return
        if b'transfer-encoding' in headers:raise OSError('Unsupported server response')
        size=int(headers.get(b'content-length',b'-1'))
        if not 0<=size<=8192:raise ValueError('Server response too large')
        if len(self.buffer)<end+4+size:return
        result=json.loads(bytes(self.buffer[end+4:end+4+size]));stage=self.stage
        self.disconnect();self.buffer=bytearray()
        missing=status==404 and result.get('error')=='Lobby not found'
        if status not in (200,201) and not (missing and (stage=='remove' or self.reconnect)):
            raise OSError('Game full' if status==409 else 'Server HTTP '+str(status))
        if stage=='remove':self.finished=True;return
        if stage=='list':
            self.games=[]
            for row in result.get('lobbies',[]):
                data=row.get('data',{})
                if row.get('max_players')==2 and row.get('player_count')==1 and data.get('v')==1 and data.get('host') in row.get('player_list',[]):
                    self.games.append((row['lobby_id'],str(data.get('name','Player'))[:32],str(data.get('clock',''))[:20]))
            self.finished=True
        elif stage=='create':self.room=result['lobby_id'];self.join()
        elif stage=='join':self.upgrade()

    def frame(self, kind, data):
        """Queue one masked WebSocket frame within the send limit."""
        from os import urandom
        size=len(data)
        if size>2048 or len(self.tx)+size+8>4096:raise OSError('Relay send overflow')
        mask=urandom(4)
        self.tx.extend((128|kind,128|size) if size<126 else (128|kind,254,size>>8,size&255))
        self.tx.extend(mask)
        for i in range(size):self.tx.append(data[i]^mask[i&3])

    def frames(self):
        """Retain incomplete frames and deliver only complete bounded messages."""
        for _ in range(4):
            buf=self.buffer
            if len(buf)<2:return
            first,second=buf[0],buf[1];kind=first&15;size=second&127;offset=2
            if first&112 or second&128 or size==127:raise ValueError('Invalid relay frame')
            if size==126:
                if len(buf)<4:return
                size=(buf[2]<<8)|buf[3];offset=4
            if size>2048 or (kind>=8 and (size>125 or not first&128)):raise ValueError('Relay frame too large')
            if len(buf)<offset+size:return
            data=bytes(buf[offset:offset+size]);self.buffer=buf[offset+size:]
            if kind==8:raise OSError('Relay disconnected')
            if kind==9:self.frame(10,data);continue
            if kind==10:continue
            if kind==0:
                if not self.fragment_kind:raise ValueError('Unexpected continuation')
            elif kind in (1,2) and not self.fragment_kind:self.fragment_kind=kind
            else:raise ValueError('Unexpected relay frame')
            if len(self.fragment)+len(data)>2048:raise ValueError('Relay message too large')
            self.fragment.extend(data)
            if first&128:
                if len(self.rx)>=4:raise OSError('Relay receive overflow')
                self.rx.append(bytes(self.fragment));self.fragment=bytearray();self.fragment_kind=0;self.ready=True

    def poll(self, now):
        """Advance at most one socket read and write per UI tick."""
        if self.finished:
            if self.error and not self.closed:raise OSError(self.error)
            return
        try:
            if self.started is None:self.started=now
            if self.stage!='relay' and ticks_diff(now,self.started)>12000:raise OSError('Internet connection timed out')
            if not self.tcp:
                events=self.poller.poll(0)
                if not events:return
                for _,flags in events:
                    if flags&(select.POLLERR|select.POLLHUP):raise OSError('Server connection failed')
                self.poller.unregister(self.sock);self.tcp=True
                if self.secure:
                    import tls
                    context=tls.SSLContext(tls.PROTOCOL_TLS_CLIENT)
                    context.verify_mode=tls.CERT_NONE
                    self.raw=self.sock
                    self.sock=context.wrap_socket(self.raw,server_hostname=HOST,do_handshake_on_connect=False)
            if self.tx:
                try:
                    count=self.sock.write(self.tx[:256]) if self.secure else self.sock.send(self.tx[:256])
                    if count:self.tx=self.tx[count:]
                except OSError as e:
                    if e.args[0] not in (11,35):raise
            try:
                data=self.sock.read(256) if self.secure else self.sock.recv(256)
                if data==b'':raise OSError('Server disconnected')
                if data:self.buffer.extend(data)
            except OSError as e:
                if not e.args or e.args[0] not in (11,35):raise
            if self.stage=='relay':self.frames()
            else:self.response()
        except (OSError,ValueError,TypeError,KeyError,MemoryError) as e:
            self.disconnect();self.finished=True
            if self.closed:self.cleanup_error=str(e)
            else:self.error=str(e);raise

    def write(self, data):
        """Queue a chess-protocol packet without waiting on the network."""
        self.frame(2,data)

    def read(self):
        """Transfer received packets to the chess session."""
        data=self.rx;self.rx=[];return data

    def close(self):
        """Close the relay and queue membership cleanup when a room exists."""
        if self.closed:return
        self.closed=True;self.disconnect();self.rx=[];self.fragment=bytearray()
        if self.room:
            self.finished=False
            try:self.request('remove','lobby/remove/',{'lobby_id':self.room,'player_id':self.player})
            except (OSError,MemoryError) as e:self.finished=True;self.cleanup_error=str(e)
        else:self.finished=True
