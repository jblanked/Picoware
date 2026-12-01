"""Bounded, acknowledged messages shared by LAN TCP and the Internet relay."""
import json
try:
    from time import ticks_diff
except ImportError:
    def ticks_diff(a,b): return a-b


class Channel:
    def __init__(self, link):
        self.link=link
        self.rx=bytearray();self.queue=[];self.sequence=0;self.received=-1
        self.pending=None;self.sent_at=None;self.tries=0;self.last_rx=None

    @property
    def idle(self):
        return self.pending is None and not self.queue and not self.link.tx

    def send(self, message):
        if len(self.queue)>=6: raise ValueError('Network queue full')
        self.queue.append(message)

    def poll(self, now):
        self.link.poll(now)
        messages=[]
        for data in self.link.read():
            for byte in data:
                if byte==10:
                    if self.rx:
                        try: packet=json.loads(self.rx.decode())
                        except (ValueError,UnicodeError): packet=None
                        self.rx=bytearray()
                        if not isinstance(packet,dict): continue
                        if set(packet)=={'a'}:
                            if type(packet['a']) is int and self.pending and packet['a']==self.sequence:
                                self.pending=None;self.sequence+=1;self.tries=0;self.last_rx=now
                        elif set(packet)=={'s','p'} and type(packet['s']) is int and isinstance(packet['p'],dict):
                            seq=packet['s']
                            if seq==self.received+1:
                                self.received=seq;messages.append(packet['p']);self.last_rx=now
                            elif seq!=self.received: continue
                            self.last_rx=now
                            # Duplicate packets get acknowledged, never applied twice.
                            self.link.write(('\n{"a":%d}\n'%seq).encode())
                    continue
                self.rx.append(byte)
                if len(self.rx)>1024: raise ValueError('Network message too large')
        if self.link.ready:
            if self.pending is None and self.queue:
                self.pending=('\n'+json.dumps({'s':self.sequence,'p':self.queue.pop(0)}, separators=(',', ':'))+'\n').encode()
                if len(self.pending)>1024: raise ValueError('Network message too large')
                self.sent_at=None
            if self.pending and not self.link.tx and (self.sent_at is None or ticks_diff(now,self.sent_at)>=getattr(self.link,'ack_timeout',5000)):
                if self.tries>=3: raise OSError('Peer not responding')
                self.link.write(self.pending);self.sent_at=now;self.tries+=1
        return messages
