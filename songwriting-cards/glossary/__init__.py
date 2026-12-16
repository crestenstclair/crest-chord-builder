"""Match each demonstration to its workbook source, independently of card order."""

from .expression import DYNAMICS, ORNAMENTS, TECHNIQUE, TIMING
from .form import DANCES, PHRASES, PROCESSES, SCHEMAS, SECTIONS
from .patterns import ACCOMPANIMENT, DEVELOPMENT, RHYTHM
from .voices import COUNTERPOINT, HARMONY, TEXTURE


def examples():
    entries = (ACCOMPANIMENT + DEVELOPMENT + RHYTHM + COUNTERPOINT + TEXTURE +
               HARMONY + ORNAMENTS + DYNAMICS + TIMING + TECHNIQUE +
               PHRASES + SECTIONS + DANCES + PROCESSES + SCHEMAS)
    by_source = {entry.slug: entry for entry in entries}
    if len(by_source) != len(entries):
        raise ValueError("Duplicate glossary source")
    return by_source
