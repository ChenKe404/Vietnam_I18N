#!/usr/bin/env python3
"""Extract Pivotal Conflict .dat resource packages.

Package layout (little-endian), confirmed against mission01.dat and
Conflict: Global Storm catalog.dat:

    offset 0
        repeated 12-byte entries until a zero hash:
            u32 name_hash
            u32 data_offset
            u32 data_size
        The first data_offset is 0xC000. Bytes between the zero
        terminator and that offset are unused padding.
        Vietnam payloads are contiguous and cover the file through EOF.
        Global Storm payloads are padded up to the next 0x800 boundary,
        so the next offset may sit past offset+size. Two entries may
        also share an offset when one size is zero.
        The same hash may appear more than once; those copies are
        identical and are written once.

    name_hash
        32-bit id used by the game catalog. The package does not store
        the original path. Extraction looks the hash up in hash.map
        (next to this script, or --hash-map) and uses that filename.
        A name stored in the payload is used only when the map has no
        entry. Otherwise the file is named with the hash.

Payload kinds written by this script:

    EOBJ  model (.evo). Fixed header: magic, u16 64, u16 3, 64-byte
          name, then padded chunk directory and tagged chunks
          (TEXL, MATL, BBOX, VBUF, FACE, SKEL, BONE, ...).
    DDS   texture (.dds), including DXT1/DXT3/DXT5 and uncompressed.
    BM    texture (.bmp).
    imgf  sprite-page descriptor (.img).
    kan   animation bank: u32 1, u32 clip_count, then clip_count
          records of 66 bytes. Each record is a u16 followed by a
          64-byte clip name such as "01Arnold-12.kan".
    skel  skeleton: u32 3 or 4, u32 0x50, 64-byte name (usually
          "NoName"), then bone records whose names are BIP01 / BONE_*.
    anim  transform track: u32 2, then float keys. No embedded name.
    loc   localisation table: u32 0, item-name list, then UTF-16 blocks.
    text  script, environment, decal and effect source.
    bin   anything else, kept so the package can be rebuilt from the index.
"""

from __future__ import annotations

import argparse
import json
import struct
import sys
from collections import Counter
from pathlib import Path

INDEX_STRIDE = 12
DATA_ALIGN = 0xC000
EOBJ_NAME_OFF = 12
EOBJ_NAME_LEN = 64
KAN_RECORD = 66
SKEL_NAME_OFF = 8
SKEL_NAME_LEN = 64


def read_cstr(buf: bytes, offset: int, limit: int) -> str:
    end = buf.find(b"\x00", offset, offset + limit)
    if end < 0:
        end = offset + limit
    raw = buf[offset:end]
    if not raw or any(c < 32 or c >= 127 for c in raw):
        return ""
    return raw.decode("ascii")


def safe_name(name: str) -> str:
    cleaned = []
    for ch in name.replace("\\", "/").strip():
        if ch in '<>:"|?*':
            cleaned.append("_")
        elif ch == "/":
            cleaned.append("_")
        else:
            cleaned.append(ch)
    text = "".join(cleaned).strip(" .")
    return text or "unnamed"


def parse_index(blob: bytes) -> list[tuple[int, int, int]]:
    if len(blob) < INDEX_STRIDE:
        raise ValueError("file is smaller than one index entry")
    first_offset = struct.unpack_from("<I", blob, 4)[0]
    if first_offset < INDEX_STRIDE or first_offset > len(blob):
        raise ValueError(f"implausible first data offset 0x{first_offset:X}")
    entries: list[tuple[int, int, int]] = []
    pos = 0
    while pos + INDEX_STRIDE <= first_offset:
        name_hash, offset, size = struct.unpack_from("<III", blob, pos)
        if name_hash == 0 and offset == 0 and size == 0:
            break
        if offset + size > len(blob):
            raise ValueError(
                f"entry 0x{name_hash:08X} exceeds file: "
                f"offset 0x{offset:X} size 0x{size:X}"
            )
        entries.append((name_hash, offset, size))
        pos += INDEX_STRIDE
    if not entries:
        raise ValueError("no index entries")
    if entries[0][1] != first_offset:
        raise ValueError("index is not contiguous with the first payload")
    cursor = entries[0][1]
    for name_hash, offset, size in entries:
        if offset < cursor or offset > len(blob):
            raise ValueError(
                f"entry 0x{name_hash:08X} steps backward: "
                f"offset 0x{offset:X}, previous end 0x{cursor:X}"
            )
        # Vietnam packs payloads back to back. Global Storm leaves
        # padding after each payload, usually up to a 0x800 boundary.
        # A zero-size entry can share its offset with the next one.
        cursor = offset + size
    if cursor > len(blob):
        raise ValueError(
            f"payloads end at 0x{cursor:X}, file size is 0x{len(blob):X}"
        )
    return entries


def kan_names(payload: bytes) -> list[str]:
    if len(payload) < 8 or struct.unpack_from("<I", payload, 0)[0] != 1:
        return []
    count = struct.unpack_from("<I", payload, 4)[0]
    if count == 0 or 8 + count * KAN_RECORD > len(payload):
        return []
    names = []
    for index in range(count):
        rec = payload[8 + index * KAN_RECORD : 8 + (index + 1) * KAN_RECORD]
        if len(rec) < 66:
            return []
        name = read_cstr(rec, 2, 64)
        if not name.lower().endswith(".kan"):
            return []
        names.append(name)
    return names


def classify(payload: bytes) -> tuple[str, str, str]:
    """Return (category, extension, embedded name)."""
    if payload.startswith(b"EOBJ"):
        return "model", ".evo", read_cstr(payload, EOBJ_NAME_OFF, EOBJ_NAME_LEN)
    if payload.startswith(b"DDS "):
        return "texture", ".dds", ""
    if payload.startswith(b"BM"):
        return "texture", ".bmp", ""
    if payload.startswith(b"imgf"):
        return "texture", ".img", read_cstr(payload, 12, 64)
    if payload.startswith(b"REFX"):
        return "material", ".rfx", ""
    # Global Storm effect / material tables. The printable name sits after the header.
    if payload.startswith(b"\x01\x09\xff\xfe"):
        name = read_cstr(payload, 0x2C, 64)
        return "material", ".fx", name
    if payload.startswith(b"\x01\x01\xfe\xff"):
        return "bin", ".bin", ""
    clips = kan_names(payload)
    if clips:
        stem = Path(clips[0]).stem
        if len(clips) > 1:
            stem = f"{stem}_bank{len(clips)}"
        return "animation", ".kan", stem
    if len(payload) >= 8:
        kind, marker = struct.unpack_from("<II", payload, 0)
        if kind in (3, 4) and marker == 0x50:
            return "skeleton", ".skel", read_cstr(payload, SKEL_NAME_OFF, SKEL_NAME_LEN)
        if kind == 2 and marker < 10_000:
            return "animation", ".anim", ""
    if payload.startswith(b"\x00\x00\x00\x00") and b".loc" in payload[:256]:
        return "text", ".loc", ""
    sample = payload[: min(128, len(payload))]
    if sample and sum(32 <= c < 127 or c in (9, 10, 13) for c in sample) / len(sample) > 0.85:
        return "text", ".txt", ""
    return "bin", ".bin", ""


def unique_path(
    folder: Path,
    stem: str,
    ext: str,
    name_hash: int,
    ordinal: int,
    used: set[Path],
) -> Path:
    """Return the output path for one payload.

    A name overwrites a file left by an earlier extract. A second
    payload in this extract that wants the same path gets the hash
    suffix, so two different files are not collapsed.
    """
    base = safe_name(stem) if stem else f"{name_hash:08X}"
    candidate = folder / f"{base}{ext}"
    if candidate not in used:
        used.add(candidate)
        return candidate
    numbered = folder / f"{base}_{name_hash:08X}{ext}"
    if numbered not in used:
        used.add(numbered)
        return numbered
    final = folder / f"{base}_{name_hash:08X}_{ordinal:04d}{ext}"
    used.add(final)
    return final


def default_hash_map() -> Path:
    """Prefer the Vietnam map.

    That file is built from both games and holds the .evo / .dds names
    that match Conflict: Global Storm indexes. The map next to this
    script is a string scan of Global.dll and does not.
    """
    vietnam = Path(r"I:\ConflictVietnam\dat\hash.map")
    if vietnam.is_file():
        return vietnam
    return Path(__file__).resolve().parent / "hash.map"


def load_hash_map(path: Path | None) -> dict[int, str]:
    if path is None or not path.is_file():
        return {}
    found: dict[int, str] = {}
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if "|" not in line or line.lstrip().startswith("#"):
            continue
        key, value = line.split("|", 1)
        value = value.split("  #", 1)[0].strip().replace("\\", "/").split("/")[-1]
        if not value:
            continue
        try:
            found[int(key.strip(), 16)] = value
        except ValueError:
            continue
    return found


def write_report(path: Path, source: Path, entries: list[dict], counts: Counter) -> None:
    lines = [
        f"source: {source}",
        f"size: {source.stat().st_size}",
        f"entries: {len(entries)}",
        f"unique hashes: {len({item['hash'] for item in entries})}",
        "counts:",
    ]
    for key, count in sorted(counts.items()):
        lines.append(f"  {key}: {count}")
    lines.append("")
    lines.append("hash       offset     size       category   file")
    for item in entries:
        lines.append(
            f"{item['hash']}  {item['offset']}  {item['size']:10d}  "
            f"{item['category']:<10} {item['file']}"
        )
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def extract(source: Path, output: Path, hash_map: dict[int, str]) -> dict:
    blob = source.read_bytes()
    entries = parse_index(blob)
    output.mkdir(parents=True, exist_ok=True)
    seen_hash: dict[int, str] = {}
    used_paths: set[Path] = set()
    written: list[dict] = []
    counts: Counter = Counter()
    duplicate_payloads = 0
    named_from_map = 0

    for ordinal, (name_hash, offset, size) in enumerate(entries):
        payload = blob[offset : offset + size]
        category, ext, embedded = classify(payload)
        counts[category] += 1
        if name_hash in seen_hash:
            duplicate_payloads += 1
            written.append(
                {
                    "hash": f"{name_hash:08X}",
                    "offset": f"{offset:08X}",
                    "size": size,
                    "category": category,
                    "file": seen_hash[name_hash],
                    "duplicate": True,
                }
            )
            continue

        mapped = hash_map.get(name_hash, "")
        if mapped:
            named_from_map += 1
        stem = Path(mapped).stem if mapped else embedded
        if mapped and Path(mapped).suffix:
            ext = Path(mapped).suffix
        folder = output / category
        folder.mkdir(exist_ok=True)
        dest = unique_path(folder, stem, ext, name_hash, ordinal, used_paths)
        dest.write_bytes(payload)
        rel = dest.relative_to(output).as_posix()
        seen_hash[name_hash] = rel
        written.append(
            {
                "hash": f"{name_hash:08X}",
                "offset": f"{offset:08X}",
                "size": size,
                "category": category,
                "name": embedded or mapped,
                "file": rel,
                "duplicate": False,
            }
        )

    manifest = {
        "source": str(source),
        "file_size": len(blob),
        "index_entries": len(entries),
        "files_written": len(seen_hash),
        "duplicate_entries": duplicate_payloads,
        "named_from_map": named_from_map,
        "counts": dict(sorted(counts.items())),
        "entries": written,
    }
    (output / "manifest.json").write_text(
        json.dumps(manifest, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )
    write_report(output / "manifest.txt", source, written, counts)
    return manifest


def collect_packages(source: Path) -> list[Path]:
    if source.is_file():
        return [source]
    if source.is_dir():
        return sorted(path for path in source.glob("*.dat") if path.is_file())
    return []


def main() -> int:
    parser = argparse.ArgumentParser(description="Extract a Conflict .dat package")
    parser.add_argument(
        "source",
        type=Path,
        nargs="?",
        help="a .dat package, or a directory of packages "
        "(default: the ConflictGlobalStorm directory next to dat/)",
    )
    parser.add_argument(
        "-o",
        "--output",
        type=Path,
        help="output directory for one package "
        "(default: dat/<package stem>; ignored when extracting a directory)",
    )
    parser.add_argument(
        "--hash-map",
        type=Path,
        default=None,
        help="hash|filename map (default: I:\\ConflictVietnam\\dat\\hash.map, "
        "then hash.map next to this script)",
    )
    args = parser.parse_args()
    script_dir = Path(__file__).resolve().parent
    source = args.source or script_dir.parent
    packages = collect_packages(source)
    if not packages:
        print(f"no .dat packages in: {source}", file=sys.stderr)
        return 1
    if args.output is not None and len(packages) != 1:
        print("--output applies to a single package", file=sys.stderr)
        return 1
    hash_map_path = args.hash_map if args.hash_map is not None else default_hash_map()
    hash_map = load_hash_map(hash_map_path)
    if hash_map:
        print(f"hash.map: {hash_map_path} ({len(hash_map)} names)")
    else:
        print(f"hash.map not found: {hash_map_path}")

    failed = 0
    for package in packages:
        output = args.output or script_dir / package.stem
        print(f"extract: {package}")
        try:
            manifest = extract(package, output, hash_map)
        except (OSError, ValueError) as exc:
            failed += 1
            print(f"  failed: {exc}", file=sys.stderr)
            continue
        print(f"  entries: {manifest['index_entries']}")
        print(f"  written: {manifest['files_written']}")
        print(f"  named from hash.map: {manifest['named_from_map']}")
        print(f"  duplicate index rows: {manifest['duplicate_entries']}")
        for key, count in manifest["counts"].items():
            print(f"    {key}: {count}")
        print(f"  output: {output}")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
