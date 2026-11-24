#!/usr/bin/env python3
"""LabWatch capture analysis: PyVCD lexer and external sigrok protocol decoders."""
from array import array
from bisect import bisect_right
import argparse
import gzip
import hashlib
from heapq import merge
import json
from pathlib import Path
import statistics
from vcd.reader import TokenKind, tokenize
from sigrok_protocols import uart, i2c


def read_vcd(path):
    traces, symbols = {}, {}
    now, timescale = 0, None
    opener = gzip.open if path.suffix == '.gz' else open
    with opener(path, 'rb') as source:
        for token in tokenize(source):
            if token.kind is TokenKind.TIMESCALE:
                timescale = (token.data.magnitude.value, token.data.unit.value)
            elif token.kind is TokenKind.VAR and token.data.size == 1:
                name = token.data.reference
                symbols[token.data.id_code] = name
                traces[name] = (array('Q'), array('B'))
            elif token.kind is TokenKind.ENDDEFINITIONS:
                if timescale != (1, 'ns'):
                    raise ValueError('Only 1 ns scalar captures are supported')
            elif token.kind is TokenKind.CHANGE_TIME:
                now = token.data
            elif token.kind is TokenKind.CHANGE_SCALAR:
                change = token.data
                if change.id_code not in symbols or change.value not in ('0', '1'):
                    continue
                times, values = traces[symbols[change.id_code]]
                value = int(change.value)
                if times and times[-1] == now:
                    values[-1] = value
                elif not times or values[-1] != value:
                    times.append(now)
                    values.append(value)
    return traces, now


def at(trace, time):
    index=bisect_right(trace[0],time)-1
    if index<0:raise ValueError('No observed initial signal level')
    return trace[1][index]


def pulses(trace):
    opened=None;result=[]
    for time,value in zip(*trace):
        if value==1:opened=time
        elif opened is not None:
            result.append({'start_ns':opened,'width_ns':time-opened});opened=None
    return result


def clip(traces,source,output,start,end):
    if start<0 or end<=start:raise ValueError('Invalid interval')
    output.parent.mkdir(parents=True,exist_ok=True)
    names=list(traces);codes={name:chr(i+33) for i,name in enumerate(names)}
    def changes(name):
        times,values=traces[name]
        begin=bisect_right(times,start);stop=bisect_right(times,end)
        for index in range(begin,stop):yield times[index],codes[name],values[index]
    with output.open('w') as dest:
        dest.write('$version LabWatch VCD window $end\n$timescale 1 ns $end\n$scope module logic $end\n')
        for name in names:dest.write(f'$var wire 1 {codes[name]} {name} $end\n')
        dest.write('$upscope $end\n$enddefinitions $end\n#0\n')
        for name in names:dest.write(f'{at(traces[name],start)}{codes[name]}\n')
        previous=None
        for time,code,value in merge(*(changes(name) for name in names)):
            if previous!=time:dest.write(f'#{time-start}\n');previous=time
            dest.write(f'{value}{code}\n')
        dest.write(f'#{end-start}\n')
    digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    output.with_suffix('.origin.json').write_text(json.dumps({'source':source.name,'source_sha256':digest(source),'start_ns':start,'end_ns':end,'output_sha256':digest(output)},indent=2)+'\n')


def analyze(source,output,windows):
    traces,end=read_vcd(source)
    report={'source':source.name,'sha256':hashlib.sha256(source.read_bytes()).hexdigest(),
            'end_ns':end,'transitions':{name:len(data[0]) for name,data in traces.items()},
            'transactions':i2c(traces['SCL'],traces['SDA'])}
    for name in ('UART_TX','UART_RX'):report[name]=uart(traces[name],end_ns=end)
    for name in ('PIR','ADC_MARK','LED'):report[name+'_pulses']=pulses(traces[name])
    scl=[t for t,v in zip(*traces['SCL']) if v]
    periods=[b-a for a,b in zip(scl,scl[1:]) if 1000<b-a<20000]
    if periods:report['scl_period_median_ns']=statistics.median(periods)
    adc=report['ADC_MARK_pulses']
    if len(adc)>1:report['adc_period_median_ns']=statistics.median(b['start_ns']-a['start_ns'] for a,b in zip(adc,adc[1:]))
    if adc:report['adc_marker_width_median_ns']=statistics.median(p['width_ns'] for p in adc)
    output.parent.mkdir(parents=True,exist_ok=True)
    output.with_suffix('.json').write_text(json.dumps(report,indent=2)+'\n')
    output.with_suffix('.uart.txt').write_text('\n'.join(f"{x['time_ns']/1e6:.6f} ms {x['text']}" for x in report['UART_TX'])+'\n')
    for specification in windows:
        name,begin,finish=specification.split(':');clip(traces,source,output.parent/(name+'.vcd'),round(float(begin)*1e6),round(float(finish)*1e6))
    print(json.dumps({k:v for k,v in report.items() if not isinstance(v,list)}))


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('source',type=Path);parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--window',action='append',default=[],help='name:start_ms:end_ms')
    args=parser.parse_args();analyze(args.source,args.output,args.window)
