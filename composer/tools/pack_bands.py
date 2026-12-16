"""Bundle a Crest Bands export for the native and web performance browsers."""

import argparse
import base64
import gzip
import hashlib
import json
from pathlib import Path
import unicodedata


def label(value):
    # The exporter substitutes these characters where filenames cannot use them.
    return unicodedata.normalize('NFC', value).replace('∕', '/').replace('꞉', ':')


def band_motion(file, root):
    path = [label(part) for part in file.relative_to(root).parent.parts]
    midi = file.read_bytes()
    if not midi.startswith(b'MThd') or len(midi) > 128 * 1024:
        raise ValueError(f'Invalid performance MIDI: {file}')
    name = label(file.stem)
    instruments = {'bass', 'drums', 'guitar', 'other'}
    group = next((part for part in reversed(path) if part.casefold() in instruments), None)
    if not group:
        group = name if name.casefold() in instruments else (path[-1] if path else '')
    key = '\0'.join([*path, name]).encode()
    return {
        'id': 'band-' + hashlib.sha256(key).hexdigest()[:24],
        'name': name, 'family': 'Bands', 'group': group, 'path': path,
        'midi': base64.b64encode(midi).decode('ascii'),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    args = parser.parse_args()
    rows = [band_motion(f, args.folder) for f in args.folder.rglob('*')
            if f.is_file() and f.suffix.lower() in ('.mid', '.midi')
            and not any(p.startswith('.') for p in f.relative_to(args.folder).parts)]
    if not 1 <= len(rows) <= 10000 or len({r['id'] for r in rows}) != len(rows):
        raise ValueError('Expected 1–10,000 distinct band tracks')
    rows.sort(key=lambda r: (r['path'][0].casefold() if r['path'] else '', r['path'][1:], r['name']))
    data = json.dumps(rows, ensure_ascii=False, separators=(',', ':')).encode()
    target = Path(__file__).resolve().parents[1] / 'browser/bands.gz'
    target.write_bytes(gzip.compress(data, compresslevel=9, mtime=0))
    print(f'Packed {len(rows)} tracks into {target} ({target.stat().st_size:,} bytes)')


if __name__ == '__main__':
    main()
