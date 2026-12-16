"""Notation for the short, original glossary demonstrations.

Parts read left to right. '+' stacks pitches, '-' rests, ':n' sets an absolute
length in quarter beats, and '!n' changes the velocity of just that attack.
Unmarked steps use the part's pulse. Bars are optional visual separators.
"""

from dataclasses import dataclass
from fractions import Fraction
from io import BytesIO

import mido


PPQ = 480
PROGRAMS = {
    "piano": 0, "bell": 10, "marimba": 12, "organ": 19, "guitar": 24,
    "harmonics": 31, "bass": 32, "violin": 40, "cello": 42, "pizzicato": 45,
    "strings": 48, "trumpet": 56, "clarinet": 71, "flute": 73, "pad": 89,
}
DRUMS = {"kick": 36, "rim": 37, "snare": 38, "clap": 39, "hat": 42, "tom": 47, "clave": 75}
VOICINGS = {
    "C": "C3+G3+E4", "C7": "C3+Bb3+E4", "C/E": "E3+G3+C4",
    "Dm": "D3+A3+F4", "D": "D3+A3+F#4", "D7": "D3+C4+F#4",
    "E": "E3+G#3+B3", "Em": "E3+G3+B3", "E7": "E3+G#3+D4",
    "F": "F3+A3+C4", "F7": "F3+A3+Eb4",
    "G": "G3+B3+D4", "G/B": "B2+G3+D4", "G7": "G2+F3+B3+D4",
    "Am": "A2+E3+C4", "A7": "A2+G3+C#4", "B7": "B2+A3+D#4+F#4",
}


def pitch(name):
    if name in DRUMS:
        return DRUMS[name]
    base = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
    return 12 * (int(name[-1]) + 1) + base[name[0]] + {"": 0, "#": 1, "b": -1}[name[1:-1]]


def ticks(beats):
    return round(PPQ * Fraction(beats))


def attack(token, start, step, gate, velocity, channel):
    sound, _, accent = token.partition("!")
    notes, _, length = sound.partition(":")
    span = ticks(length or step)
    duration = round(span * gate)
    if not 0 < duration <= span or not 1 <= int(accent or velocity) <= 127:
        raise ValueError(f"Invalid duration or velocity: {token}")
    events = []
    if notes != "-":
        for name in notes.split("+"):
            key = pitch(name)
            events.append((start, mido.Message("note_on", note=key, velocity=int(accent or velocity), channel=channel)))
            events.append((start + duration, mido.Message("note_off", note=key, velocity=0, channel=channel)))
    return span, events


def segment(start, initial, end, value):
    if start >= end:
        raise ValueError("Automation must move forward")
    if value != initial:
        for tick in range(start + PPQ // 24, end, PPQ // 24):
            yield tick, initial + (value - initial) * (tick - start) / (end - start)


def automation(points, channel, *, bend=False):
    """Sample linear segments for MIDI players that hold rather than interpolate CCs."""
    def message(value):
        if bend:
            # General MIDI defaults to a two-semitone bend range.
            return mido.Message("pitchwheel", channel=channel, pitch=round(8191 * value / 200))
        return mido.Message("control_change", channel=channel, control=11, value=round(value))

    previous = None
    for beat, value in points:
        end = ticks(beat)
        if previous:
            for tick, level in segment(*previous, end, value):
                yield tick, message(level)
        yield end, message(value)
        previous = end, value


def midi_track(events, end):
    track = mido.MidiTrack()
    last = 0
    for at, message in sorted(events, key=lambda event: event[0]):
        track.append(message.copy(time=at - last))
        last = at
    if end < last:
        raise ValueError("Event beyond the end of the part")
    track.append(mido.MetaMessage("end_of_track", time=end - last))
    return track


@dataclass(frozen=True)
class Part:
    name: str
    phrase: str
    step: float = 1
    instrument: str = "piano"
    velocity: int = 80
    gate: float = 1
    expression: tuple = ()
    bend: tuple = ()

    def labels(self):
        """Keep the written accidentals and drum names that MIDI numbers lose."""
        names = set(self.phrase.replace("|", " ").replace("+", " ").split())
        pitches = {token.split(":")[0].split("!")[0] for token in names}
        return {pitch(name): name.replace("#", "♯").replace("b", "♭") for name in pitches if name != "-"}

    def render(self, channel):
        events = [(0, mido.MetaMessage("track_name", name=self.name))]
        if self.instrument == "drums":
            channel = 9
        else:
            events.append((0, mido.Message("program_change", program=PROGRAMS[self.instrument], channel=channel)))
        events.extend(automation(self.expression, channel))
        events.extend(automation(self.bend, channel, bend=True))
        start = 0
        for token in self.phrase.replace("|", " ").split():
            span, notes = attack(token, start, self.step, self.gate, self.velocity, channel)
            events.extend(notes)
            start += span
        return midi_track(events, start)


def chords(phrase, step=2, *, gate=1):
    def voicing(token):
        name, sep, length = token.partition(":")
        return ("-" if name == "-" else VOICINGS[name]) + sep + length

    return Part("Harmony", " ".join(map(voicing, phrase.split())), step, "strings", 58, gate)


def drums(name, phrase, step=1):
    return Part(name, phrase, step, "drums", 85, .85)


@dataclass(frozen=True)
class Example:
    slug: str
    definition: str
    exercise: str
    listen: str
    parts: tuple[Part, ...]
    bpm: int
    meter: tuple[int, int]
    changes: tuple

    def midi(self):
        conductor = [(0, mido.MetaMessage("time_signature", numerator=self.meter[0], denominator=self.meter[1]))]
        for beat, bpm in ((0, self.bpm), *self.changes):
            conductor.append((ticks(beat), mido.MetaMessage("set_tempo", tempo=mido.bpm2tempo(bpm))))
        file = mido.MidiFile(ticks_per_beat=PPQ)
        file.tracks.append(midi_track(conductor, conductor[-1][0]))
        file.tracks.extend(part.render(i) for i, part in enumerate(self.parts))
        buffer = BytesIO()
        file.save(file=buffer)
        return buffer.getvalue()


def example(slug, definition, exercise, listen, *parts, bpm=96, meter=(4, 4), changes=()):
    return Example("gl-" + slug, definition, exercise, listen, parts, bpm, meter, changes)
