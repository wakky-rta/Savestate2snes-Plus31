# SPDX-License-Identifier: GPL-3.0-or-later
"""Create the two v0.5.2 release ZIPs from an explicit, hash-checked list."""
import hashlib
from pathlib import Path
import zipfile

ROOT = Path(__file__).resolve().parents[2]
CONFIG = ROOT / '.github/release'
OUT = ROOT / 'dist'


def digest(blob):
    return hashlib.sha256(blob).hexdigest()


def win_file(name):
    if name.startswith('source/'):
        return (ROOT / name[len('source/'):]).read_bytes()
    if name.endswith(('.exe', '.dll')):
        return (ROOT / 'build/runtime' / name).read_bytes()
    if name == 'README.txt':
        return (CONFIG / name).read_text(encoding='utf-8').replace('\n', '\r\n').encode('utf-8-sig')
    if name.startswith('licenses/'):
        return (CONFIG / name).read_bytes()
    if name in ('License-GPL3.txt', 'memorypreset.json'):
        return (ROOT / name).read_bytes()
    raise ValueError(name)


def assemble(name, hashes, count, reader):
    items = {}
    manifest = (CONFIG / hashes).read_bytes()
    for line in manifest.decode('utf-8').splitlines():
        expected, rel = line.split('  ', 1)
        if rel in items or '..' in Path(rel).parts or Path(rel).is_absolute():
            raise ValueError(rel)
        data = reader(rel)
        if digest(data) != expected:
            raise ValueError(f'Unexpected SHA-256 for {rel}: {digest(data)}')
        items[rel] = data
    if len(items) != count:
        raise ValueError(f'Unexpected file count for {name}')
    items['SHA256SUMS.txt'] = manifest
    target = OUT / (name + '.zip')
    with zipfile.ZipFile(target, 'w') as z:
        for rel in sorted(items):
            entry = zipfile.ZipInfo(name + '/' + rel, (2026, 12, 30, 0, 0, 0))
            entry.create_system = 3
            entry.external_attr = (0o100755 if rel.endswith(('.sh', '.exe')) else 0o100644) << 16
            mode = zipfile.ZIP_STORED if rel.endswith('.xz') else zipfile.ZIP_DEFLATED
            z.writestr(entry, items[rel], compress_type=mode, compresslevel=9)
    with zipfile.ZipFile(target) as z:
        if z.testzip() or len(set(f.lower() for f in z.namelist())) != len(items):
            raise ValueError('Invalid archive')
        for rel, expected in items.items():
            if z.read(name + '/' + rel) != expected:
                raise ValueError(rel)
    print(target.name, len(items), 'files verified')
    return target


if __name__ == '__main__':
    OUT.mkdir(exist_ok=True)
    win = assemble('Savestate2snes-Plus31-v0.5.2-win64', 'win64.sha256', 103, win_file)
    qt = assemble('Qt-5.15.2-sources', 'qt.sha256', 2, lambda rel: (ROOT / 'build/qt-src' / rel).read_bytes())
    checksums = ''.join(f'{digest(path.read_bytes())}  {path.name}\n' for path in (qt, win))
    (OUT / 'SHA256SUMS.txt').write_bytes(checksums.encode('ascii'))
    print(checksums)
