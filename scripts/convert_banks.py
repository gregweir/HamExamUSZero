#!/usr/bin/env python3
"""Validate the committed NCVEC snapshots and generate offline assets."""

import argparse
from collections import Counter
import gzip
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
POOLS = (
    ("technician", "2026-2030", "T", 409, 35, 3),
    ("general", "2023-2027", "G", 423, 35, 1),
    ("extra", "2024-2028", "E", 599, 50, 10),
)
MAX_SIDE = 300  # 320x170 display, with horizontal margin and vertical scrolling.
MARGIN = 4
FIGURE_CAP = 15_000
TOTAL_CAP = 200_000


def nonblank(value):
    return isinstance(value, str) and bool(value.strip())


def read_pool(path, prefix, count, section_count, figure_count, images):
    rows = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(rows, list) or len(rows) != count:
        raise ValueError(f"{path.name}: expected {count} questions")
    entries, references, ids = [], {}, set()
    id_pattern = re.compile(rf"({prefix}[0-9][A-Z])[0-9]{{2}}(?:-[0-9]+)?")
    for index, row in enumerate(rows, start=1):
        def require(valid, field, detail):
            if not valid:
                raise ValueError(f"{path.name} row {index}: {field} {detail}")

        require(isinstance(row, dict), "row", "must be an object")
        question_id = row.get("id")
        match = id_pattern.fullmatch(question_id) if isinstance(question_id, str) else None
        require(match and question_id not in ids, "id", "must be valid and unique")
        ids.add(question_id)
        question, answers, correct = row.get("question"), row.get("answers"), row.get("correct")
        require(nonblank(question), "question", "must contain text")
        require(isinstance(answers, list) and len(answers) == 4 and all(map(nonblank, answers)),
                "answers", "must contain four non-empty options")
        require(type(correct) is int and 0 <= correct <= 3, "correct", "must be an integer from 0 to 3")
        require(row.get("correct_letter") == "ABCD"[correct], "correct_letter", "does not match correct")
        figure = row.get("figure")
        require(isinstance(figure, str), "figure", "must be a filename or an empty string")
        if figure:
            require(figure in images, "figure", f"{figure!r} is missing from data/figures")
            references[question_id] = figure
        entries.append(dict(id=question_id, s=match[1], q=question, o=answers, a=correct))
    sections = Counter(entry["s"] for entry in entries)
    figures = set(references.values())
    if len(sections) != section_count or len(figures) != figure_count:
        raise ValueError(f"{path.name}: expected {section_count} sections and {figure_count} figures")
    print(f"{path.stem}: {len(entries)} questions, {len(sections)} sections, "
          f"{len(figures)} figures in {len(references)} questions")
    return entries, references


def compress_figure(magick, source):
    # Hold the pixel dimensions fixed while reducing the maximum palette size.
    inner_side = MAX_SIDE - 2 * MARGIN
    for colors in range(256, 7, -8):
        png = subprocess.check_output([
            magick, str(source), "-background", "white", "-alpha", "remove", "-alpha", "off",
            "-fuzz", "2%", "-trim", "+repage", "-resize", f"{inner_side}x{inner_side}>",
            "-bordercolor", "white", "-border", str(MARGIN), "+dither", "-colors", str(colors),
            "-strip", "-define", "png:exclude-chunks=all", "PNG8:-",
        ])
        if len(png) <= FIGURE_CAP:
            width, height = struct.unpack_from(">II", png, 16)
            print(f"  {source.name}: {width}x{height}, {len(png):,} bytes (palette limit {colors})")
            return png
    raise ValueError(f"{source.name}: no palette met the {FIGURE_CAP:,}-byte limit")


def build(source, output, magick):
    images = {path.name: path for path in (source / "figures").iterdir()}
    invalid = [name for name, path in images.items()
               if not path.is_file() or not re.fullmatch(r"[a-z][0-9]?-\d+\.png", name)]
    if invalid:
        raise ValueError(f"Invalid filenames in data/figures: {', '.join(sorted(invalid))}")
    banks, references = {}, {}
    for exam, period, prefix, count, sections, figures in POOLS:
        rows, mapping = read_pool(source / f"{exam}-{period}.json", prefix, count, sections, figures, images)
        data = json.dumps(rows, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        banks[f"{exam}.json.gz"] = gzip.compress(data, compresslevel=9, mtime=0)
        references.update(mapping)
    unused = images.keys() - set(references.values())
    if unused:
        raise ValueError(f"Unreferenced figures: {', '.join(sorted(unused))}")
    if len(images) != 14 or len(references) != 45:
        raise ValueError("Expected exactly 14 figures across 45 questions")
    if not magick:
        raise ValueError("ImageMagick (magick or convert) is required to prepare the figures")

    compressed = {name: compress_figure(magick, path) for name, path in sorted(images.items())}
    total = sum(map(len, compressed.values()))
    print(f"Figures: {total:,} bytes combined")
    if total > TOTAL_CAP:
        raise ValueError(f"Figures exceed the {TOTAL_CAP:,}-byte budget")

    # The generated index keeps figure references outside the five-field bank JSON.
    # The assembly and the C++ index share the same symbol names.
    symbols = {name: "figure_" + Path(name).stem.replace("-", "_") for name in compressed}
    index = [f"FIGURE({symbol})\n" for symbol in symbols.values()]
    index.extend(f'FIGURE_QUESTION("{qid}", {symbols[name]})\n' for qid, name in sorted(references.items()))
    assembly = [f'embed {symbol}, "figures/{name}"\n' for name, symbol in symbols.items()]
    assets = {**banks, **{f"figures/{name}": data for name, data in compressed.items()},
              "figures.inc": "".join(index).encode(), "figures.S": "".join(assembly).encode()}
    for name, data in assets.items():
        path = output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=ROOT / "data")
    parser.add_argument("--output", type=Path, default=ROOT / "build/data")
    parser.add_argument("--magick", default=shutil.which("magick") or shutil.which("convert"))
    args = parser.parse_args()
    try:
        build(args.source, args.output, args.magick)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
