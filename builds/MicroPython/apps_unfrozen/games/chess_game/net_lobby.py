"""Bounded LAN discovery: UDP query, unicast replies, no address sweep."""
import socket
import json
from .net_channel import ticks_diff
from .net_wifi import ipv4
PORT=42638
QUERY=b'PICOCHESS_DISCOVER_1'

def address(ip,port):
    return socket.getaddrinfo(ip,port,socket.AF_INET,socket.SOCK_DGRAM)[0][-1]

def peer_ip(peer):
    if isinstance(peer,tuple):return peer[0]
    return socket.inet_ntop(socket.AF_INET,socket.sockaddr(peer)[1])


class Lobby:
    def __init__(self, offer=None):
        self.sock=None;self.offer=offer;self.games=[];self.last=None;self.revision=0
        try:
            self.sock=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
            self.sock.setblocking(False)
            self.sock.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
            if offer is None:
                try:self.sock.setsockopt(socket.SOL_SOCKET,socket.SO_BROADCAST,1)
                except TypeError:
                    from struct import pack
                    self.sock.setsockopt(socket.SOL_SOCKET,socket.SO_BROADCAST,pack('i',1))
                self.sock.bind(address('0.0.0.0',0))
            else:self.sock.bind(address('0.0.0.0',PORT))
        except Exception:
            self.close();raise

    def poll(self, now):
        if self.sock is None:return
        if self.offer is None:
            if self.last is None or ticks_diff(now,self.last)>=2000:
                self.sock.sendto(QUERY,address('255.255.255.255',PORT));self.last=now
            fresh=[g for g in self.games if ticks_diff(now,g[4])<7000]
            if len(fresh)!=len(self.games):self.games=fresh;self.revision+=1
        for _ in range(2):
            try:data,peer=self.sock.recvfrom(384)
            except OSError as e:
                if e.args and e.args[0] in (11,35):break
                raise
            if self.offer is not None:
                if data==QUERY:self.sock.sendto(self.offer,peer)
                continue
            try:
                reply=json.loads(data)
                if reply.get('v')!=1:continue
                host=reply['host'];clock=reply['clock'];side=reply['side']
                if not isinstance(host,str) or not 1<=len(host)<=32 or any(ord(c)<32 or ord(c)==127 for c in host):continue
                if not isinstance(clock,str) or len(clock)>20 or any(ord(c)<32 or ord(c)==127 for c in clock) or side not in (-1,1):continue
                ip=ipv4(peer_ip(peer));entry=(ip,host,clock,side,now)
                for i,game in enumerate(self.games):
                    if game[0]==ip:
                        if game[:4]!=entry[:4]:self.revision+=1
                        self.games[i]=entry;break
                else:
                    if len(self.games)<8:self.games.append(entry);self.revision+=1
            except (ValueError,TypeError,KeyError):pass

    def close(self):
        if self.sock:
            self.sock.close();self.sock=None
