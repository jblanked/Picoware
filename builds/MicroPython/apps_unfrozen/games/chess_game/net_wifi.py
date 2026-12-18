"""Nonblocking local-network transport; Picoware owns the Wi-Fi connection."""
import socket
import select
from .net_channel import ticks_diff
PORT=42637


def ipv4(text):
    parts=text.strip().split('.')
    if len(parts)!=4 or any(not p.isdigit() or len(p)>3 or int(p)>255 for p in parts):
        raise ValueError('Enter an IPv4 address')
    return '.'.join(str(int(p)) for p in parts)


class WiFiLink:
    def __init__(self, host, address='', port=PORT):
        self.tx=bytearray();self.tx_at=0;self.rx=[];self.ready=False
        self.listener=None;self.sock=None;self.started=None
        self.poller=select.poll();self.host=host
        try:
            self.sock=socket.socket();self.sock.setblocking(False)
            if host:
                self.sock.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
                self.sock.bind(socket.getaddrinfo('0.0.0.0',port,0,socket.SOCK_STREAM)[0][-1])
                self.sock.listen(1);self.listener=self.sock;self.sock=None
            else:
                address=ipv4(address)
                try: self.sock.connect(socket.getaddrinfo(address,port,0,socket.SOCK_STREAM)[0][-1])
                except OSError as e:
                    if e.args[0] not in (11,115,119): raise
                self.poller.register(self.sock,select.POLLOUT)
        except Exception:
            self.close();raise

    def write(self, data):
        if len(self.tx)+len(data)>2048: raise OSError('Network send overflow')
        self.tx.extend(data)

    def read(self):
        data=self.rx;self.rx=[];return data

    def poll(self, now):
        if self.started is None:self.started=now
        if not self.ready:
            if self.listener:
                try:
                    self.sock,_=self.listener.accept();self.sock.setblocking(False)
                    self.listener.close();self.listener=None;self.ready=True
                except OSError as e:
                    if e.args[0] not in (11,35):raise
            elif self.sock:
                for _,flags in self.poller.poll(0):
                    if flags&(select.POLLERR|select.POLLHUP): raise OSError('Connection refused')
                    if flags&select.POLLOUT:
                        self.poller.unregister(self.sock);self.ready=True
            if not self.host and not self.ready and ticks_diff(now,self.started)>15000:
                raise OSError('Connection timed out')
        if not self.ready:return
        if self.tx:
            try:
                count=self.sock.send(self.tx[self.tx_at:self.tx_at+256])
                if count:
                    self.tx_at+=count
                    if self.tx_at==len(self.tx):self.tx=bytearray();self.tx_at=0
            except OSError as e:
                if e.args[0] not in (11,35):raise
        try:
            data=self.sock.recv(256)
            if data==b'':raise OSError('Peer disconnected')
            if data:self.rx.append(data)
        except OSError as e:
            if not e.args or e.args[0] not in (11,35):raise

    def close(self):
        for sock in (self.sock,self.listener):
            if sock:
                try:sock.close()
                except OSError:pass
        self.sock=self.listener=None;self.ready=False;self.tx=bytearray();self.tx_at=0;self.rx=[]
