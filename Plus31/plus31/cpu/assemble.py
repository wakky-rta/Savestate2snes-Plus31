#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build all twelve fixed images using ca65 and ld65. --check compares in place."""
from pathlib import Path
import argparse
import hashlib
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
NAMES = ('save4', 'load4', 'switch1', 'switch2', 'switch3', 'switch4')


def build(check=False):
    images = {}
    with tempfile.TemporaryDirectory() as name:
        obj = Path(name) / 'client.o'
        out = Path(name) / 'client.bin'
        for port, action, tag in ((port, action, name) for port in (2, 1)
                                  for action, name in enumerate(NAMES)):
            if port == 1:
                tag = 'p1_' + tag
            subprocess.run(['ca65', '-D', f'ACTION={action}', '-D', f'PORT={port}',
                            HERE/'client.s', '-o', obj], check=True)
            subprocess.run(['ld65', '-C', HERE/'client.cfg', obj, '-o', out], check=True)
            code = out.read_bytes()
            if len(code) != 320:
                raise RuntimeError(f'{tag}: expected 320 bytes')
            inc = HERE/(tag+'.inc')
            text = ''.join('"'+code[i:i+16].hex()+'"\n' for i in range(0,320,16))
            if check and inc.read_text(encoding='ascii') != text:
                raise RuntimeError(f'{tag}: generated image differs from packaged file')
            images[inc] = text
            print(tag, hashlib.sha256(code).hexdigest())
    if not check:
        for inc, text in images.items():
            inc.write_text(text,encoding='ascii')


if __name__=='__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--check', action='store_true')
    build(p.parse_args().check)
