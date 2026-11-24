"""Check LabWatch source boundaries, storage layout and vendored ADC integrity."""
from pathlib import Path
import hashlib
import json
import re

ROOT = Path(__file__).resolve().parents[1]
FW = ROOT / 'firmware'


def require(condition, message):
    if not condition:
        raise SystemExit('LabWatch project check: ' + message)


def source(relative):
    return (FW / relative).read_text(encoding='utf-8')


def verify_portable_contracts():
    # Application rules and MPU decoding must remain independent of the board HAL.
    permitted_system = {'stdbool.h', 'stdint.h', 'stddef.h', 'stdio.h', 'string.h',
                        'limits.h', 'math.h', 'stdlib.h'}
    portable = [p for directory in ('App', 'Devices') for p in (FW / directory).glob('*.[ch]')]
    local_headers = {p.name for p in portable if p.suffix == '.h'} | {'clock16.h'}
    for path in portable:
        content = path.read_text(encoding='utf-8')
        includes = re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', content, re.M)
        for header in includes:
            require(header in local_headers or header in permitted_system,
                    f'{path.relative_to(FW)} imports unsupported {header}')
        require(not re.search(r'\b(?:HAL_\w+|GPIO[A-F]|stm32c0xx\w*)\b', content),
                f'{path.relative_to(FW)} depends on platform hardware')
    instrument = source('App/instrument.c')
    for api in ('instrument_pir', 'instrument_adc', 'instrument_fault', 'instrument_command'):
        require(re.search(r'\b' + api + r'\s*\(', instrument), f'missing product rule {api}')


def verify_journal_contract():
    header = source('App/journal.h')
    constants = {}
    for name in ('LW_PAGE_BYTES', 'LW_RECORD_BYTES', 'LW_JOURNAL_SLOTS'):
        match = re.search(r'^#define\s+' + name + r'\s+(\d+)u?\s*$', header, re.M)
        require(match is not None, 'missing journal layout constant ' + name)
        constants[name] = int(match.group(1))
    require(constants['LW_PAGE_BYTES'] == 2048 and constants['LW_RECORD_BYTES'] == 32,
            'journal page/record geometry differs from reserved flash layout')
    require(constants['LW_JOURNAL_SLOTS'] * constants['LW_RECORD_BYTES'] == 2 * constants['LW_PAGE_BYTES'],
            'journal slot count does not fill exactly two pages')
    implementation = source('App/journal.c')
    for name in ('journal_crc', 'journal_open', 'journal_append', 'journal_record'):
        require(re.search(r'\b' + name + r'\s*\(', implementation), 'missing ' + name)
    storage = source('Platform/storage.c')
    require('0x08007000u' in storage and 'FLASH_TYPEPROGRAM_DOUBLEWORD' in storage,
            'flash adapter no longer matches the reserved two-page region')
    require('0x08007000' in (FW / 'STM32C031C6Tx_FLASH.ld').read_text() or
            '28K' in (FW / 'STM32C031C6Tx_FLASH.ld').read_text(),
            'linker must reserve space for journal')
    require('lw_printf' in source('Platform/logfmt.h') and 'format(printf' in source('Platform/logfmt.h'),
            'log formatter must retain compile-time printf validation')


def verify_vendor_adc():
    manifest = json.loads((ROOT / 'docs/lab2/adc-vendor-manifest.json').read_text())
    for relative, digest in manifest['files'].items():
        path = FW / 'Drivers/STM32C0xx_HAL_Driver' / relative
        require(path.is_file(), 'missing vendor file ' + relative)
        require(hashlib.sha256(path.read_bytes()).hexdigest() == digest,
                'modified ADC vendor file ' + relative)


if __name__ == '__main__':
    verify_portable_contracts()
    verify_journal_contract()
    verify_vendor_adc()
    require('HAL_Delay(1000)' not in source('Core/Src/main.c'), 'blocking starter loop remains')
    print('LabWatch: portable instrument, journal layout, log format and ADC vendor checks passed')
