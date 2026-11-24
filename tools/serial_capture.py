#!/usr/bin/env python3
"""Capture raw UART and a host-clock command timeline with pySerial 3.5."""
import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import time
import serial


def parse_plan(path, duration):
    entries = json.loads(path.read_text()) if path else []
    if not isinstance(entries, list):
        raise ValueError('schedule must be a list')
    previous = -1.0
    for item in entries:
        at = float(item['after_seconds'])
        if at < previous or at < 0 or at >= duration or not isinstance(item['text'], str):
            raise ValueError('schedule times must be ordered and within the capture')
        item['text'].encode('ascii')
        previous = at
    return entries


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--port', required=True, help='RFC2217 local port number or pySerial URL')
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--seconds', type=float, default=65)
    parser.add_argument('--schedule', type=Path)
    args = parser.parse_args()
    if args.seconds <= 0:
        parser.error('--seconds must be positive')
    try:
        plan = parse_plan(args.schedule, args.seconds)
    except (ValueError, KeyError, TypeError, UnicodeError) as error:
        parser.error(str(error))
    endpoint = f'rfc2217://localhost:{args.port}' if args.port.isdecimal() else args.port
    args.output.parent.mkdir(parents=True, exist_ok=True)
    manifest = args.output.with_suffix('.session.json')
    info = {'started_utc': datetime.now(timezone.utc).isoformat(), 'endpoint': endpoint,
            'state': 'recording', 'commands': [], 'clock': 'host monotonic; not MCU time'}
    manifest.write_text(json.dumps(info, indent=2) + '\n')
    begin = time.monotonic()
    reason = 'duration_elapsed'
    try:
        with serial.serial_for_url(endpoint, baudrate=115200, timeout=.05) as uart, args.output.open('wb') as out:
            next_command = 0
            while True:
                elapsed = time.monotonic() - begin
                if elapsed >= args.seconds:
                    break
                if next_command < len(plan) and elapsed >= float(plan[next_command]['after_seconds']):
                    command = plan[next_command]['text']
                    payload = (command + '\n').encode('ascii')
                    actual = uart.write(payload)
                    info['commands'].append({'wall_seconds': elapsed, 'command': command, 'bytes_written': actual})
                    if actual != len(payload):
                        raise IOError('short UART write')
                    next_command += 1
                    continue
                chunk = uart.read(max(1, min(uart.in_waiting, 4096)))
                if chunk:
                    out.write(chunk)
                    out.flush()
    except (OSError, serial.SerialException) as error:
        reason = str(error)
    finally:
        info.update(state='finished', duration_seconds=time.monotonic()-begin, end_reason=reason)
        if args.output.exists():
            data=args.output.read_bytes();info.update(uart_bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
        manifest.write_text(json.dumps(info, indent=2)+'\n')
    if reason != 'duration_elapsed':
        raise SystemExit(reason)


if __name__ == '__main__':
    main()
