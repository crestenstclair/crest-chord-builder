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
    if len(path) != 5 or path[4] not in ('Bass', 'Drums', 'Guitar', 'Other'):
        raise ValueError(f'Expected Band/Song/Part/Section/Instrument: {file}')
    midi = file.read_bytes()
    if not midi.startswith(b'MThd') or len(midi) > 128 * 1024:
        raise ValueError(f'Invalid performance MIDI: {file}')
    name = label(file.stem)
    key = '\0'.join([*path, name]).encode()
    return {
        'id': 'band-' + hashlib.sha256(key).hexdigest()[:24],
        'name': name, 'family': 'Bands', 'group': path[4], 'path': path,
        'midi': base64.b64encode(midi).decode('ascii'),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    args = parser.parse_args()
    rows = [band_motion(f, args.folder) for f in args.folder.rglob('*.mid')]
    if not 1 <= len(rows) <= 10000 or len({r['id'] for r in rows}) != len(rows):
        raise ValueError('Expected 1–10,000 distinct band tracks')
    rows.sort(key=lambda r: (r['path'][0].casefold(), r['path'][1:], r['name']))
    data = json.dumps(rows, ensure_ascii=False, separators=(',', ':')).encode()
    target = Path(__file__).resolve().parents[1] / 'browser/bands.gz'
    target.write_bytes(gzip.compress(data, compresslevel=9, mtime=0))
    print(f'Packed {len(rows)} tracks into {target} ({target.stat().st_size:,} bytes)')


if __name__ == '__main__':
    main()
