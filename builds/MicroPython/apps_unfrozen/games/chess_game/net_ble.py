"""Paced Nordic UART transport; Channel assembles newline-delimited messages."""
from .net_channel import ticks_diff


class Discovery:
    def __init__(self, bluetooth):
        self.bt=bluetooth;self.games=[];self.revision=0;self.closed=False;self.finished=False
        if not bluetooth:raise OSError('Bluetooth unavailable')
        if bluetooth.is_connected or bluetooth.is_peripheral_connected or bluetooth.is_scanning:
            raise OSError('Bluetooth is busy')
        self.previous=bluetooth._scan_callback
        if not bluetooth.scan(duration_ms=5000,callback=self.found):
            self.close();raise OSError('Bluetooth scan failed')

    def found(self, kind, address, name, rssi, data):
        if self.closed or not name.startswith('PicoChess-'):return
        address=(kind,bytes(address))
        if any(g[0]==address for g in self.games):return
        if len(self.games)>=16:return
        self.games.append((address,name,str(rssi)+' dBm',1));self.revision+=1

    def poll(self, now):
        if not self.finished and not self.bt.is_scanning:
            self.finished=True;self.revision+=1

    def close(self):
        if self.closed:return
        self.closed=True
        if self.bt.is_scanning:self.bt.scan_stop()
        self.bt.on_scan(self.previous)


class BLELink:
    # One ATT payload per UI poll, with time for the peer to drain its IRQ queue.
    chunk_size=20
    interval=30
    ack_timeout=15000
    idle_timeout=60000
    heartbeat_ms=5000

    def __init__(self, bluetooth, host, address=None):
        self.bt=bluetooth;self.host=host;self.ready=False;self.closed=False
        self.tx=bytearray();self.rx=[];self.rx_size=0;self.error=None
        self.started=None;self.last_tx=None;self.waiting=False;self.wait_at=None
        self.subscribed=False;self.subscribing=False;self.discovered=False;self.tx_count=0
        if not bluetooth:raise OSError('Bluetooth unavailable')
        if bluetooth.is_connected or bluetooth.is_peripheral_connected or bluetooth.is_scanning:
            raise OSError('Bluetooth is busy')
        self.previous=(bluetooth.callback,bluetooth._write_callback,bluetooth._notify_callback)
        bluetooth.callback=self.event
        bluetooth.on_write(self.receive if host else None)
        bluetooth.on_notify(None if host else self.receive)
        try:
            if host:
                suffix=bluetooth.mac_address.replace(':','')[-6:]
                if not bluetooth.start_peripheral('PicoChess-'+suffix):raise OSError('Cannot advertise game')
            elif not address or not bluetooth.connect(address[0],address[1]):
                raise OSError('Cannot connect to game')
        except Exception:
            self.close();raise

    def event(self, event, data):
        if event in (2,8):self.error='Bluetooth disconnected'
        elif event==12:
            if data[1]:self.error='Bluetooth discovery failed'
            else:self.discovered=True
        elif event==17:
            if data[2]:self.error='Bluetooth write failed'
            elif self.subscribing:self.subscribed=True
            self.waiting=False

    def receive(self, data):
        if self.closed:return
        if self.rx_size+len(data)>2048 or len(self.rx)>=128:
            self.error='Bluetooth receive overflow';return
        # IRQ data may reference temporary storage. Parse only on the UI thread.
        self.rx.append(bytes(data));self.rx_size+=len(data)

    def read(self):
        data=self.rx;self.rx=[];self.rx_size=0;return data

    def write(self, data):
        if self.closed:raise OSError('Bluetooth closed')
        if len(self.tx)+len(data)>2048:raise OSError('Bluetooth send overflow')
        self.tx.extend(data)

    def poll(self, now):
        if self.closed:return
        if self.error:raise OSError(self.error)
        if self.tx_count and not self.waiting:
            self.tx=self.tx[self.tx_count:];self.tx_count=0
        if self.started is None:self.started=now
        if not self.ready:
            if self.host:self.ready=self.bt.is_peripheral_connected
            elif self.discovered and self.bt.is_uart_ready():
                if not self.subscribing:
                    self.subscribing=True;self.waiting=True;self.wait_at=now
                    if not self.bt.subscribe():raise OSError('Bluetooth subscribe failed')
                if self.subscribed:self.ready=True
            if not self.host and not self.ready and ticks_diff(now,self.started)>15000:
                raise OSError('Bluetooth connection timed out')
        if self.waiting:
            if ticks_diff(now,self.wait_at)>5000:raise OSError('Bluetooth write timed out')
            return
        if not self.ready or not self.tx:return
        if self.last_tx is not None and ticks_diff(now,self.last_tx)<self.interval:return
        chunk=bytes(self.tx[:self.chunk_size])
        if self.host:sent=self.bt.send(chunk)
        else:
            self.subscribing=False;self.waiting=True;self.wait_at=now;self.tx_count=len(chunk)
            sent=self.bt.write(chunk,response=True)
        if not sent:raise OSError('Bluetooth send failed')
        if self.host:self.tx=self.tx[len(chunk):]
        self.last_tx=now

    def close(self):
        if self.closed:return
        self.closed=True;self.ready=False;self.tx=bytearray();self.rx=[];self.rx_size=0
        if self.host:
            # Prevent the wrapper's disconnect IRQ from restarting advertising.
            self.bt._peripheral_registered=False
            for handle in tuple(self.bt.central_connections):self.bt.disconnect(handle)
            self.bt.stop_peripheral()
        else:self.bt.disconnect()
        self.bt.callback=self.previous[0]
        self.bt.on_write(self.previous[1]);self.bt.on_notify(self.previous[2])
