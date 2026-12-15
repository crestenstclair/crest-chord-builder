"""Install the local build, preserving any previous Crest Composer bundle."""

import argparse
from datetime import datetime
from pathlib import Path
import shutil
import subprocess
import tempfile


def install_timeline_surface(composer):
    source = composer / 'live/CrestTimeline'
    target = Path.home() / 'Music/Ableton/User Library/Remote Scripts/CrestTimeline'
    target.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now().strftime('%Y%m%d-%H%M%S-%f')
    for file in sorted(source.glob('*.py')):
        dst = target / file.name
        if dst.exists():
            if dst.read_bytes() == file.read_bytes():
                continue
            backup = Path.home() / 'Library/Application Support/Crest Composer/Backups' / stamp / 'CrestTimeline'
            backup.mkdir(parents=True, exist_ok=True)
            shutil.copy2(dst, backup / file.name)
        with tempfile.NamedTemporaryFile(dir=target, delete=False) as temp:
            temp.write(file.read_bytes())
        Path(temp.name).replace(dst)
    print(f'Installed Live Control Surface: {target}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    variant = parser.add_mutually_exclusive_group()
    variant.add_argument('--v2', action='store_true', help='Install the side-by-side v2 VST3 from build/v2')
    variant.add_argument('--midi-engine', action='store_true', help='Install the private engine for Crest Composer MIDI v2')
    args = parser.parse_args()
    composer = Path(__file__).resolve().parents[1]
    name = 'Crest Composer v2.vst3' if args.v2 else 'Crest Composer.vst3'
    build = composer / ('build/v2' if args.v2 else 'build')
    destination = Path.home() / 'Library/Audio/Plug-Ins/VST3' / name
    if args.midi_engine:
        name = 'Crest Composer MIDI Engine.vst3'
        build = composer / 'build/midi-engine'
        destination = Path.home() / 'Library/Application Support/Crest Composer/MIDI Engine' / name
    source = build / 'CrestComposer_artefacts/Release/VST3' / name
    subprocess.run(['codesign', '--verify', '--deep', '--strict', str(source)], check=True)
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent, prefix='.composer-') as staging:
        staged = Path(staging) / name
        shutil.copytree(source, staged, symlinks=True)
        subprocess.run(['codesign', '--verify', '--deep', '--strict', str(staged)], check=True)
        backup = None
        if destination.exists():
            stamp = datetime.now().strftime('%Y%m%d-%H%M%S-%f')
            backup = Path.home() / 'Library/Application Support/Crest Composer/Backups' / stamp / name
            backup.parent.mkdir(parents=True, exist_ok=False)
            destination.rename(backup)
        try:
            staged.rename(destination)
        except OSError:
            if backup is not None:
                backup.rename(destination)
            raise
    print(f'Installed {destination}')
    if not (args.v2 or args.midi_engine):
        install_timeline_surface(composer)
    if backup is not None:
        print(f'Previous bundle: {backup}')


if __name__ == '__main__':
    main()
