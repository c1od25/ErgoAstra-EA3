#!/usr/bin/env python3
"""Generate an IDF application from Zephyr PT_LOAD regions, including padding.

Zephyr's linker assigns flash-file offsets to p_paddr. ESP images load RAM at
runtime addresses, so give esptool a temporary ELF with p_paddr = p_vaddr.
The canonical ELF and its debug symbols remain untouched.
"""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def load_address_elf(data):
    if len(data) < 52 or data[:7] != b'\x7fELF\x01\x01\x01':
        raise ValueError('TinyUF2 requires a little-endian ELF32 image')
    if struct.unpack_from('<H', data, 18)[0] != 94:
        raise ValueError('TinyUF2 converter requires Xtensa ELF')
    phoff = struct.unpack_from('<I', data, 28)[0]
    phsize, phcount = struct.unpack_from('<HH', data, 42)
    if phsize != 32 or phcount == 0 or phoff < 52 or phoff + phsize * phcount > len(data):
        raise ValueError('Invalid ELF program header table')
    result = bytearray(data)
    for i in range(phcount):
        off = phoff + i * phsize
        kind, fileoff, vaddr, _paddr, filesz, memsz, _flags, _align = struct.unpack_from(
            '<8I', data, off)
        if kind != 1:
            continue
        if filesz > memsz or (filesz and fileoff + filesz > len(data)):
            raise ValueError('Invalid ELF load region')
        struct.pack_into('<I', result, off + 12, vaddr)
    return bytes(result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--esptool', required=True)
    parser.add_argument('--chip', choices=['esp32s3'], required=True)
    parser.add_argument('operation', choices=['elf2image'])
    parser.add_argument('--flash_mode', required=True)
    parser.add_argument('--flash_freq', required=True)
    parser.add_argument('--flash_size', required=True)
    parser.add_argument('-o', required=True)
    parser.add_argument('input')
    args = parser.parse_args()
    normalized = load_address_elf(Path(args.input).read_bytes())
    with tempfile.TemporaryDirectory(prefix='ea3-tinyuf2-elf-') as directory:
        source = Path(directory)/'application-load-addresses.elf'
        source.write_bytes(normalized)
        subprocess.run([sys.executable, args.esptool, '--chip', args.chip, 'elf2image',
                        '--use_segments', '--flash_mode', args.flash_mode,
                        '--flash_freq', args.flash_freq, '--flash_size', args.flash_size,
                        '-o', args.o, str(source)], check=True)


if __name__ == '__main__':
    main()
