# /// script
# requires-python = ">=3.10"
# dependencies = ["openpyxl>=3.1,<4", "mido>=1.3,<2"]
# ///
"""Make a portable, offline card browser and its JSON library from the workbook."""

import argparse
import base64
import json
import re
from pathlib import Path
from urllib.parse import unquote, urlsplit

import mido
import openpyxl


HERE = Path(__file__).resolve().parent
PITCHES = "C C♯ D E♭ E F F♯ G A♭ A B♭ B".split()


def records(sheet, headers):
    if [cell.value for cell in sheet[3]] != headers:
        raise ValueError(f"Unexpected columns on {sheet.title}; check row 3.")
    for row in sheet.iter_rows(min_row=4):
        if any(cell.value is not None for cell in row):
            yield row


def web_url(cell):
    url = cell.hyperlink.target if cell.hyperlink else ""
    return url if urlsplit(url).scheme in ("http", "https") else None


def index_by_id(items):
    index = {}
    for item in items:
        key = item["id"]
        if not key or key in index:
            raise ValueError(f"Missing or duplicate ID: {key}")
        index[key] = item
    return index


BANK_COLUMNS = ["ID", "Deck", "Card", "Added exercise", "Exercise listening prompt",
                "Also useful for", "Collection", "Source title", "Source ID", "Your cards"]
LEGACY_COLUMNS = ["ID", "Deck", "Card", "Try it on your passage", "Listen for",
                  "Also useful for", "Adapted from", "Source title", "Source ID", "Your cards"]


def read_bank(sheet):
    columns = LEGACY_COLUMNS if sheet["G3"].value == "Adapted from" else BANK_COLUMNS
    if sheet.max_column == 11:
        columns = [*columns[:3], "Description", *columns[3:]]
    for row in records(sheet, columns):
        key, deck, title, *description, prompt, listen, related, kind, source, source_id, group = row
        card = {
            "id": key.value, "deck": deck.value, "title": title.value,
            "tryIt": prompt.value, "listenFor": listen.value, "alsoUsefulFor": related.value,
            "collection": kind.value, "sourceTitle": source.value, "sourceId": source_id.value,
            "sourceUrl": web_url(source), "yourCards": group.value,
        }
        if description and description[0].value:
            card["description"] = description[0].value
        yield card


def legacy_collection(card, excerpts):
    if card["yourCards"] in ("Original lists", "Both"):
        return "Melody cards" if card["sourceId"].startswith("m") else "General comp cards"
    if card["id"] in excerpts:
        return "Lesson notes"
    if card["collection"] == "Note adaptation":
        # These supplemental exercises never had a standalone source card.
        return "Workbook exercises"
    if card["collection"] == "Glossary adaptation":
        return "Glossary"
    return card["collection"]


def restore_wording(cards, notes, legacy):
    """Recover titles from the first workbook and decode the lesson line separators."""
    excerpts = {}
    for note in notes:
        excerpts.setdefault(note["cardId"], note["excerpt"])
    for card in cards.values():
        if not legacy:
            if card["collection"] == "Lesson notes":
                card["title"] = card["title"].replace("  /  ", "\n")
            continue
        kind = legacy_collection(card, excerpts)
        card["collection"] = kind
        if kind == "Lesson notes":
            card["title"] = excerpts[card["id"]]
        elif kind != "Workbook exercises":
            card["title"] = card["sourceTitle"]
        if kind in ("Melody cards", "General comp cards", "Lesson notes", "MIDI study"):
            card["tryIt"] = card["listenFor"] = None
    return excerpts


def read_sources(sheet):
    columns = ["Original title", "Writing area", "Adaptation IDs", "Original collection",
               "Original focus", "Source ID"]
    for title, areas, ids, collection, focus, key in records(sheet, columns):
        yield {
            "id": key.value, "title": title.value, "url": web_url(title),
            "areas": areas.value.split(", "), "collection": collection.value, "focus": focus.value,
            "cardIds": [] if ids.value == "Reference only" else ids.value.split(", "),
        }


def related_card(cards, key, deck, title):
    card = cards[key.value]
    if (card["deck"], card["title"]) != (deck.value, title.value):
        raise ValueError(f"Card mismatch for {key.value} at {key.parent.title}!{key.coordinate}")
    return card


def read_notes(sheet, cards):
    columns = ["Lesson", "Note excerpt", "Deck", "Related card", "ID"]
    has_context = sheet.max_column == 7
    if has_context:
        columns.extend(["Lesson context", "Piece"])
    elif sheet.max_column == 6:
        # The legacy reading notes were interpretations, not lesson quotations.
        columns.append("Reading notes")
    for date, excerpt, deck, title, key, *extra in records(sheet, columns):
        card = related_card(cards, key, deck, title)
        note = {
            "cardId": card["id"], "lesson": date.value, "url": web_url(date),
            "excerpt": excerpt.value.replace("  /  ", "\n"),
        }
        if has_context and extra[0].value:
            note["context"] = extra[0].value.replace("  /  ", "\n")
            if extra[1].value:
                note["piece"] = extra[1].value
        yield note


def track_notes(track, ticks_per_beat):
    tick = 0
    active = {}
    notes = []
    for event in track:
        tick += event.time
        if event.type not in ("note_on", "note_off"):
            continue
        key = (event.channel, event.note)
        if event.type == "note_on" and event.velocity:
            if key in active:
                raise ValueError(f"Overlapping MIDI note {key} in {track.name}")
            active[key] = (tick, event.velocity)
            continue
        start, velocity = active.pop(key)
        pitch = event.note
        notes.append({
            "name": f"{PITCHES[pitch % 12]}{pitch // 12 - 1}", "midi": pitch,
            "beat": start / ticks_per_beat, "duration": (tick - start) / ticks_per_beat,
            "velocity": velocity,
        })
    if active:
        raise ValueError(f"Unfinished MIDI notes in {track.name}")
    return sorted(notes, key=lambda note: note["beat"])


def read_score(path):
    midi = mido.MidiFile(path)
    ticks = midi.ticks_per_beat
    tempos, meters, tracks = [], [], []
    tick = 0
    for event in midi.merged_track:
        tick += event.time
        if event.type == "set_tempo":
            tempos.append((tick, mido.tempo2bpm(event.tempo)))
        if event.type == "time_signature":
            meters.append({"beat": tick / ticks, "numerator": event.numerator,
                           "denominator": event.denominator})
    if len(tempos) != 1 or tempos[0][0] != 0:
        raise ValueError(f"Expected one starting tempo in {path.name}")
    for track in midi.tracks:
        notes = track_notes(track, ticks)
        if notes:
            tracks.append({"name": track.name, "notes": notes})
    return {"tempo": tempos[0][1], "beats": tick / ticks, "meters": meters, "tracks": tracks}


def read_studies(sheet, cards, midi_dir):
    columns = ["ID", "Deck", "Card", "Original exercise", "Original listening test",
               "Study ID", "Play", "Original title"]
    if sheet["D3"].value == "Example exercise":
        columns[3:5] = ["Example exercise", "Example listening test"]
    for key, deck, title, exercise, listen, study_id, play, original in records(sheet, columns):
        card = related_card(cards, key, deck, title)
        filename = Path(unquote(urlsplit(play.hyperlink.target).path)).name
        # A new demonstration of a lesson is distinct from its notebook source.
        lesson_example = card["collection"] == "Lesson notes" and study_id.value == f"lesson-{card['id'].lower()}"
        if ((card["sourceId"] != study_id.value and not lesson_example) or not re.fullmatch(r"[\w-]+\.mid", filename)
                or filename != f"{study_id.value}.mid"):
            raise ValueError(f"Unexpected MIDI link for {card['id']}")
        # Read only the matching filename inside the explicitly supplied directory.
        yield {
            "cardId": card["id"], "id": study_id.value, "title": original.value,
            "exercise": exercise.value, "listenFor": listen.value, "midiFile": filename,
            "score": read_score(midi_dir / filename) if midi_dir else None,
        }


def read_piles(sheet, cards):
    piles = {}
    for column in sheet.columns:
        name = column[0].value
        ids = [cell.value for cell in column[1:] if cell.value and cell.data_type != "f"]
        if len(set(ids)) != len(ids) or not set(ids) <= cards.keys():
            raise ValueError(f"Invalid card IDs in {name}")
        piles[name] = ids
    if set(piles["All cards"]) != cards.keys():
        raise ValueError("The draw pile does not match the card bank.")
    return piles


def library(path, midi_dir):
    book = openpyxl.load_workbook(path)
    cards = index_by_id(read_bank(book["Bank"]))
    sources = index_by_id(read_sources(book["Source index"]))
    for source in sources.values():
        if any(cards[key]["sourceId"] != source["id"] for key in source["cardIds"]):
            raise ValueError(f"Source mismatch for {source['id']}")
    draw = book["Draw"]
    notes = list(read_notes(book["Card notes"], cards))
    studies = list(read_studies(book["MIDI studies"], cards, midi_dir))
    excerpts = restore_wording(cards, notes, legacy=book["Bank"]["G3"].value == "Adapted from")
    piles = read_piles(book["Piles"], cards)
    for key in piles["Original lists"]:
        card = cards[key]
        source = sources[card["sourceId"]]
        if not card["title"] or card["sourceTitle"] != source["title"] or card["tryIt"] or card["listenFor"]:
            raise ValueError(f"{key}: preserve the list entry in Source title without added prompts")
    for key in set(piles["Marked in lessons"]) - set(piles["Original lists"]):
        card = cards[key]
        if not card["title"] or not excerpts.get(key) or card["tryIt"] or card["listenFor"]:
            raise ValueError(f"{key}: keep a title and a separate lesson excerpt without added prompts")
    return {
        "format": "songwriting-cards", "version": 2, "workbook": path.name,
        "guidance": draw["A2"].value,
        "decks": {row[0].value: row[4].value for row in draw.iter_rows(min_row=19, max_row=29)},
        "piles": piles,
        "cards": [cards[key] for key in sorted(cards)],
        "notes": notes,
        "studies": studies,
        "sources": list(sources.values()),
    }


def omit_personal_links(data):
    """Keep citations, but don't publish links into private notebooks or shared transcripts."""
    for collection, field in (("cards", "sourceUrl"), ("notes", "url"), ("sources", "url")):
        for item in data[collection]:
            host = urlsplit(item[field] or "").hostname
            if host in ("app.notion.com", "notes.wisprflow.ai"):
                item[field] = None


def build():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("workbook", type=Path)
    parser.add_argument("--midi-dir", type=Path, help="Include the linked study MIDI notes and playback")
    parser.add_argument("--output", type=Path, help="Defaults to the workbook folder")
    parser.add_argument("--pages", action="store_true", help="Build the public GitHub Pages files")
    args = parser.parse_args()
    if args.pages and not args.output:
        parser.error("--pages requires an explicit --output directory")
    data = library(args.workbook, args.midi_dir)
    if args.pages:
        omit_personal_links(data)
    output = args.output or args.workbook.parent
    output.mkdir(parents=True, exist_ok=True)
    text = json.dumps(data, ensure_ascii=False, indent=2) + "\n"
    html = (HERE / "index.html").read_text()
    html = html.replace("/* styles */", (HERE / "cards.css").read_text())
    html = html.replace("/* browser */", (HERE / "cards.js").read_text())
    if args.midi_dir:
        midi = {s["midiFile"]: base64.b64encode((args.midi_dir / s["midiFile"]).read_bytes()).decode("ascii")
                for s in data["studies"]}
        html = html.replace("<!-- midi -->", f'<script id="midi" type="application/json">{json.dumps(midi)}</script>')
    # A literal closing script tag in a workbook cell must stay JSON text.
    html = html.replace("<!-- library -->", text.replace("<", r"\u003c"))
    page_name = "index.html" if args.pages else "Songwriting Cards.html"
    json_name = "songwriting-cards.json" if args.pages else "Songwriting Cards.json"
    (output / page_name).write_text(html, encoding="utf-8")
    (output / json_name).write_text(text, encoding="utf-8")
    print(f"{len(data['cards'])} cards, {len(data['notes'])} notes, "
          f"{len(data['studies'])} studies, {len(data['sources'])} sources → {output}")


if __name__ == "__main__":
    build()
