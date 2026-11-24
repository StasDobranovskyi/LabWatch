"""Protocol decoding with sigrok-cli/libsigrokdecode, 100 ns sample resolution.

The source VCD remains authoritative. Chunks overlap by 20 ms and are assigned
by START time; only annotations whose complete transaction is present are used.
"""
from bisect import bisect_right, bisect_left
from heapq import merge
from pathlib import Path
import re
import subprocess
import tempfile

QUANTUM_NS = 100
WINDOW_NS = 2_000_000_000
OVERLAP_NS = 20_000_000
ANNOTATION = re.compile(r'^(\d+)-(\d+) \S+: (.*)$')


def _state(trace, time):
    pos = bisect_right(trace[0], time) - 1
    if pos < 0:
        raise ValueError('No initial logic level in capture')
    return trace[1][pos]


def _write_chunk(file, channels, start, end):
    with file.open('w') as out:
        out.write('$timescale 1 ns $end\n$scope module logic $end\n')
        for index, name in enumerate(channels):
            out.write(f'$var wire 1 {chr(33+index)} {name} $end\n')
        out.write('$upscope $end\n$enddefinitions $end\n#0\n')
        def changes(times, vals, symbol, lo, hi):
            return ((times[i], symbol, vals[i]) for i in range(lo, hi))
        iterators = []
        for index, (name, trace) in enumerate(channels.items()):
            symbol = chr(33+index)
            out.write(f'{_state(trace,start)}{symbol}\n')
            times, vals = trace
            lo, hi = bisect_right(times, start), bisect_right(times, end)
            iterators.append(changes(times, vals, symbol, lo, hi))
        last = -1
        for time, symbol, value in merge(*iterators):
            if time != last:
                out.write(f'#{time-start}\n');last = time
            out.write(f'{value}{symbol}\n')
        out.write(f'#{end-start}\n')


def _annotations(channels, duration, decoder, classes):
    with tempfile.TemporaryDirectory(prefix='labwatch-sigrok-') as folder:
        chunk = Path(folder)/'trace.vcd'
        for core in range(0, duration + 1, WINDOW_NS):
            lo=max(0,core-OVERLAP_NS);hi=min(duration,core+WINDOW_NS+OVERLAP_NS)
            if hi<=lo:continue
            _write_chunk(chunk,channels,lo,hi)
            command=['sigrok-cli','-i',str(chunk),'-I','vcd:downsample=100',
                     '-P',decoder,'--protocol-decoder-samplenum','-A',classes]
            completed=subprocess.run(command,check=True,capture_output=True,text=True)
            rows=[]
            for line in completed.stdout.splitlines():
                match=ANNOTATION.match(line)
                if match:
                    rows.append((lo+int(match[1])*QUANTUM_NS,lo+int(match[2])*QUANTUM_NS,match[3]))
            yield core,min(duration,core+WINDOW_NS),rows


def uart(trace, baud=115200, end_ns=None):
    duration=trace[0][-1] if end_ns is None else end_ns
    byte_events=[]
    for core,end,rows in _annotations({'RX':trace},duration,
            f'uart:rx=RX:baudrate={baud}:format=hex','uart=rx-start:rx-data:rx-warnings'):
        start=None
        for time,_,message in rows:
            if message=='Start bit':
                # Restore the source edge after sigrok's 100 ns resampling.
                i=bisect_right(trace[0],time+QUANTUM_NS)-1
                start=trace[0][i] if i>=0 and trace[1][i]==0 else time
            elif re.fullmatch(r'[0-9A-Fa-f]{2}',message) and start is not None:
                if core<=start<end:byte_events.append((start,int(message,16)))
                start=None
    lines=[];payload=bytearray();line_start=None
    for timestamp,byte in sorted(byte_events):
        if line_start is None:line_start=timestamp
        if byte==10:
            lines.append({'time_ns':line_start,'text':payload.decode('ascii','replace').rstrip('\r')})
            payload.clear();line_start=None
        else:payload.append(byte)
    return lines


def i2c(scl, sda):
    duration=max(scl[0][-1],sda[0][-1])+10_000;transactions=[]
    classes='i2c=start:repeat-start:stop:ack:nack:address-read:address-write:data-read:data-write'
    for core,end,rows in _annotations({'SCL':scl,'SDA':sda},duration,'i2c:scl=SCL:sda=SDA',classes):
        current=None
        for time,_,message in rows:
            if current is not None and time-current['start_ns']>15_000_000:
                # A missing STOP/START in a malformed capture must not make
                # a later address appear to belong to an earlier request.
                current.update(end_ns=None,end='INCOMPLETE')
                if core<=current['start_ns']<end:transactions.append(current)
                current=None
            if message in ('Start','Repeat start'):
                if current is not None:
                    current.update(end_ns=time,end='RESTART')
                    if core<=current['start_ns']<end:transactions.append(current)
                current={'start_ns':time,'bytes':[],'acks':[],'byte_end_ns':[]}
            elif current is not None and message=='Stop':
                current.update(end_ns=time,end='STOP')
                if core<=current['start_ns']<end:transactions.append(current)
                current=None
            elif current is not None and message.startswith(('Address write:','Address read:','Data write:','Data read:')):
                typ,value=message.split(': ',1);byte=int(value,16)
                if typ.startswith('Address'):byte=(byte<<1)|(typ=='Address read')
                current['bytes'].append(int(byte))
            elif current is not None and message in ('ACK','NACK') and len(current['acks'])<len(current['bytes']):
                current['acks'].append(message=='ACK');current['byte_end_ns'].append(time)
        if current is not None and core<=current['start_ns']<end:
            current.update(end_ns=None,end='INCOMPLETE');transactions.append(current)
    return transactions
