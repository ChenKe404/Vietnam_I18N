#!/usr/bin/env python3
"""Build a hash.map from Conflict binaries and .dat payloads.

The catalog lookup in Vietnam.exe (0x52D1F7, also reached through
0x455D18) hashes a NUL-terminated byte string:

    state starts at 1
    for each byte, A-Z is folded to a-z (CRT tolower, ASCII path)
    each bit is taken LSB first
    feedback = input_bit XOR state[0] XOR state[1] XOR state[21] XOR state[31]
    state = (state << 1) | feedback

That value is the name_hash stored in each 12-byte .dat index record.
Verified against Conflict: Vietnam catalog.dat: font_l.krn, Weaps.txt,
and the other static catalog names land on the matching entries.

Model and texture filenames are not in the DLLs. They sit in the .dat
payloads:

    EOBJ name at +12, stored as "<name>.evo"
    EOBJ TEXL records, stored as "<texture>.dds"
    imgf page name at +12, stored as "<page>.dds"
    PhysicsVehicle text whose Geometry is a model name, stored as
    "<Geometry>.phy" (Vietnam.exe loads "%s" plus ".phy")
    Character skins are built in MPD.cpp as "CSkins_" + faction +
    role letter + ".txt": SAS_/US_ with R/S/H/C (rifle, sniper,
    heavy, command). The hash folds case, so the stored form uses
    the uppercase letters from the "R.txt" table.
    Mission scripts are "<level>.si", built in LoadEnvironment and
    read by CLevelInformation::ReadMissionScriptInfo.
    Locale bundles are "<level>.BLF" (Locale.cpp appends ".BLF").
    The menu bundle uses the fallback name "Default".
    Helicopter and plane dynamics tables are "<model>.dyn".
    CDynamicDataManager copies the object model name and appends
    ".dyn" before the catalog lookup (DynamicData.cpp).
    Dot3 bump pages are "<texture>_BUMP.dds". RenderEffects lists
    them as NORMAL_MAP "STEM_BUMP" next to BASE_MAP "STEM". The
    catalog stores the DDS name. Only stems whose color page is
    already an index entry are used.

Those forms hash to the package entry that holds the file.
Sprite-page descriptors themselves (.img) are not named by this hash.

Vietnam.exe also builds these names from the level stem (Mission01, ...):

    %s.FAS   loading-bar statistics ("Loading Bar")
    %s.hmp   compressed heightmap
    %s.oct   octree ("OCTREE")
    %s.rfx   EnvEdit render-effect text
    <shader>.fxo   CFXManager::LoadAll, format "%s%s.fxo" with an empty
                   directory prefix. Shader stems sit next to FXEffects.cpp
                   (Default, Detail, Water, Bloom, DepthOfField, ...).

extract_dat.py --hash-map reads lines of the form:

    hash|filename

The hash is 8 hex digits. The filename is the basename after the last
slash or backslash. Lines starting with # are comments.

Usage:
    python make_hash_map.py Vietnam.dll Vietnam.exe -o hash.map
    python make_hash_map.py --game I:\\ConflictVietnam --dat I:\\ConflictVietnam -o hash.map
    python extract_dat.py mission01.dat out --hash-map hash.map
"""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path


HASH_INIT = 1
# Vietnam.exe 0x52D1F7: taps 0, 1, 21, 31 after ASCII tolower.
MIN_STRING = 4
MAX_STRING = 260


def name_hash(text: bytes) -> int:
    """Hash a filename the way the game catalog lookup does."""
    state = HASH_INIT
    bit = 1
    index = 0
    for _ in range(len(text) * 8):
        char = text[index]
        if 0x41 <= char <= 0x5A:
            char += 0x20
        feedback = (
            (1 if char & bit else 0)
            ^ (state & 1)
            ^ ((state >> 1) & 1)
            ^ ((state >> 21) & 1)
            ^ ((state >> 31) & 1)
        )
        state = ((state << 1) | feedback) & 0xFFFFFFFF
        bit = (bit << 1) & 0xFF
        if bit == 0:
            bit = 1
            index += 1
    return state


def _pe_sections(blob: bytes) -> list[tuple[int, int]]:
    if len(blob) < 0x40 or blob[:2] != b"MZ":
        return [(0, len(blob))]
    pe = struct.unpack_from("<I", blob, 0x3C)[0]
    if pe + 24 > len(blob) or blob[pe:pe + 4] != b"PE\x00\x00":
        return [(0, len(blob))]
    nsec = struct.unpack_from("<H", blob, pe + 6)[0]
    opt = struct.unpack_from("<H", blob, pe + 20)[0]
    off = pe + 24 + opt
    ranges = []
    for i in range(nsec):
        ent = off + i * 40
        if ent + 24 > len(blob):
            break
        raw_size, raw = struct.unpack_from("<II", blob, ent + 16)
        if raw_size and raw < len(blob):
            ranges.append((raw, min(len(blob), raw + raw_size)))
    return ranges or [(0, len(blob))]


def iter_static_strings(blob: bytes):
    """Yield ASCII and UTF-16LE C strings from PE section bytes."""
    for start, end in _pe_sections(blob):
        yield from _ascii_strings(blob, start, end)
        yield from _utf16_strings(blob, start, end)


def _ascii_strings(blob: bytes, start: int, end: int):
    cur = bytearray()
    for pos in range(start, end):
        char = blob[pos]
        if 32 <= char < 127:
            if len(cur) < MAX_STRING:
                cur.append(char)
            continue
        if char == 0 and MIN_STRING <= len(cur) <= MAX_STRING:
            yield bytes(cur)
        cur = bytearray()


def _utf16_strings(blob: bytes, start: int, end: int):
    pos = start if start % 2 == 0 else start + 1
    cur = bytearray()
    while pos + 1 < end:
        char = blob[pos]
        high = blob[pos + 1]
        if high == 0 and 32 <= char < 127:
            if len(cur) < MAX_STRING:
                cur.append(char)
            pos += 2
            continue
        if high == 0 and char == 0 and MIN_STRING <= len(cur) <= MAX_STRING:
            yield bytes(cur)
        cur = bytearray()
        pos += 2


def name_forms(text: bytes) -> list[bytes]:
    """Full string, basename, and the stem before the last dot."""
    forms = [text]
    base = text.replace(b"/", b"\\").rsplit(b"\\", 1)[-1]
    if base and base not in forms:
        forms.append(base)
    if b"." in base:
        stem = base.rsplit(b".", 1)[0]
        if stem and stem not in forms:
            forms.append(stem)
    return forms


def display_name(text: bytes) -> str:
    base = text.replace(b"/", b"\\").rsplit(b"\\", 1)[-1]
    return base.decode("ascii", "replace")


def add_name(
    found: dict[int, str],
    origins: dict[int, str],
    filename: str,
    source: str,
) -> None:
    raw = filename.encode("ascii", "replace")
    if not raw or raw == b"?":
        return
    digest = name_hash(raw)
    previous = found.get(digest)
    if previous is None:
        found[digest] = filename
        origins[digest] = source
        return
    if previous.lower() == filename.lower():
        return
    origins[digest] += f"; collision {filename} from {source}"


def read_ascii(buf: bytes, offset: int, limit: int) -> str:
    if offset < 0 or offset >= len(buf):
        return ""
    end = buf.find(b"\x00", offset, min(len(buf), offset + limit))
    raw = buf[offset:end if end >= 0 else min(len(buf), offset + limit)]
    if not raw or any(char < 32 or char >= 127 for char in raw):
        return ""
    return raw.decode("ascii")


def parse_index(blob: bytes) -> list[tuple[int, int, int]]:
    if len(blob) < 16:
        return []
    first = struct.unpack_from("<I", blob, 4)[0]
    if first < 12 or first > len(blob):
        return []
    entries = []
    pos = 0
    while pos + 12 <= first:
        name_hash_value, offset, size = struct.unpack_from("<III", blob, pos)
        if name_hash_value == 0 and offset == 0 and size == 0:
            break
        if offset > len(blob) or size > len(blob) or offset + size > len(blob):
            break
        entries.append((name_hash_value, offset, size))
        pos += 12
    return entries


# CFXManager::LoadAll joins an empty prefix with these stems and ".fxo".
# The stems are the identifiers next to FXEffects.cpp in Vietnam.exe.
SHADER_FXO = (
    "Default",
    "DefaultNoTint",
    "DefaultPT",
    "DefaultNoTintPT",
    "Detail",
    "DetailNoTint",
    "DetailPT",
    "DetailNoTintPT",
    "Dot3",
    "Dot3NoCol",
    "EnvMap",
    "EnvMapDetail",
    "EnvMapDetailPT",
    "EnvMapGlass",
    "EnvMapGlassPT",
    "EnvMapPT",
    "EnvMapTextGlass",
    "EnvMapTextGlassPT",
    "Bloom",
    "BloomMRT",
    "BloomMRTAdd",
    "DepthOfField",
    "ProcClouds",
    "FactorMinusNoiseSquared8Bit",
    "FactorMinusNoiseSquared8Bit_WithBump",
    "Water",
    "WaterPT",
    "WaterEnvMap",
    "WaterEnvMapPT",
    "WaterCourseMultiPass",
    "WaterCourseMultiTexture",
    "WaterCourseMultiTexturePT",
    "WaterCourseMTEnvMap",
    "WaterCourseMTEnvMapPT",
)

# Vietnam.exe sprintf stems: "%s.FAS", "%s.hmp", plus ".oct" / ".rfx"
# used by the same MissionNN level loader. ".si" is appended in
# LoadEnvironment before ReadMissionScriptInfo. ".BLF" is appended by
# CLocale::LoadCompiledBinary.
LEVEL_EXTENSIONS = (".fas", ".hmp", ".oct", ".rfx", ".si", ".BLF")

# MPD.cpp copies "CSkins_" then a faction prefix (SAS_/US_) then
# R.txt / S.txt / H.txt / C.txt. Those eight files are the SAS and
# US character-skin lists in catalog.dat.
SKIN_FACTIONS = ("SAS_", "US_")
SKIN_ROLES = ("R", "S", "H", "C")


def payload_names(blob: bytes, offset: int, size: int) -> list[str]:
    """Filenames stored inside one model, texture, or physics payload."""
    payload = blob[offset:offset + size]
    names = []
    if payload.startswith(b"EOBJ"):
        model = read_ascii(payload, 12, 64)
        if model:
            names.append(model if model.lower().endswith(".evo") else model + ".evo")
        texl = payload.find(b"TEXL")
        if texl >= 0 and texl + 8 <= len(payload):
            count = struct.unpack_from("<I", payload, texl + 4)[0]
            cursor = texl + 8
            for _ in range(min(count, 256)):
                if cursor + 68 > len(payload):
                    break
                texture = read_ascii(payload, cursor + 4, 64)
                cursor += 68
                if texture and texture.lower() != "default":
                    if not texture.lower().endswith(".dds"):
                        texture += ".dds"
                    names.append(texture)
    elif payload.startswith(b"imgf"):
        page = read_ascii(payload, 12, 64)
        if page:
            names.append(page if page.lower().endswith(".dds") else page + ".dds")
    elif payload.startswith(b"Version"):
        # Physics definition. The catalog loads "<Geometry>.phy".
        geometry = _physics_geometry(payload)
        if geometry:
            names.append(geometry + ".phy")
    return names


def _physics_geometry(payload: bytes) -> str:
    text = payload[:512].decode("ascii", "replace")
    for line in text.splitlines():
        stripped = line.strip()
        if stripped.lower().startswith("geometry"):
            _, _, value = stripped.partition("=")
            return value.strip()
    return ""


def package_index_hashes(blob: bytes) -> set[int]:
    return {digest for digest, _offset, _size in parse_index(blob)}


def structural_names(packages: list[Path]) -> list[tuple[str, str]]:
    """Names built by Vietnam.exe from a level stem or a shader stem.

    A name is kept only when its hash is an index entry in one of the
    packages. That is the same check the catalog lookup does.
    """
    present: set[int] = set()
    stems: list[tuple[str, str]] = []
    for path in packages:
        blob = path.read_bytes()
        present.update(package_index_hashes(blob))
        stem = path.stem
        if stem[:1].isalpha() and stem[-1:].isdigit():
            stems.append((stem, path.name))
    found: list[tuple[str, str]] = []
    seen: set[str] = set()
    for stem, source in stems:
        # The loader folds case, so Mission01.fas and mission01.fas match.
        # Keep the package stem's own capitalisation.
        label = stem[:1].upper() + stem[1:]
        for ext in LEVEL_EXTENSIONS:
            filename = label + ext
            key = filename.lower()
            if key in seen:
                continue
            if name_hash(filename.encode("ascii")) in present:
                seen.add(key)
                found.append((filename, source))
    for filename in (name + ".fxo" for name in SHADER_FXO):
        if name_hash(filename.encode("ascii")) in present:
            found.append((filename, "Vietnam.exe"))
    for faction in SKIN_FACTIONS:
        for role in SKIN_ROLES:
            filename = f"CSkins_{faction}{role}.txt"
            if name_hash(filename.encode("ascii")) in present:
                found.append((filename, "Vietnam.exe"))
    # Menu/catalog locale bundle. LoadEnvironment falls back to this
    # name when the level pointer is null.
    if name_hash(b"Default.BLF") in present:
        found.append(("Default.BLF", "Vietnam.exe"))
    # CDynamicDataManager appends ".dyn" to the object model name.
    # Keep the name only when that hash is an index entry.
    for path in packages:
        blob = path.read_bytes()
        for digest, offset, size in parse_index(blob):
            payload = blob[offset:offset + min(size, 16)]
            if not payload.startswith(b"EOBJ"):
                continue
            model = read_ascii(blob, offset + 12, 64)
            if not model:
                continue
            filename = model + ".dyn"
            key = filename.lower()
            if key in seen or name_hash(filename.encode("ascii")) not in present:
                continue
            seen.add(key)
            found.append((filename, path.name))
    # RenderEffects NORMAL_MAP tokens are STEM_BUMP. The catalog file
    # is that token plus ".dds". Emit it only when the color page
    # STEM.dds is already an index entry, so a bump token with no
    # color sibling is not invented.
    color_stems: set[str] = set()
    for path in packages:
        blob = path.read_bytes()
        for digest, offset, size in parse_index(blob):
            payload = blob[offset:offset + size]
            if not payload.startswith(b"EOBJ"):
                continue
            texl = payload.find(b"TEXL")
            if texl < 0 or texl + 8 > len(payload):
                continue
            count = struct.unpack_from("<I", payload, texl + 4)[0]
            cursor = texl + 8
            for _ in range(min(count, 256)):
                if cursor + 68 > len(payload):
                    break
                texture = read_ascii(payload, cursor + 4, 64)
                cursor += 68
                if not texture or texture.lower() == "default":
                    continue
                stem = texture[:-4] if texture.lower().endswith(".dds") else texture
                color = stem + ".dds"
                if name_hash(color.encode("ascii")) in present:
                    color_stems.add(stem)
    for stem in sorted(color_stems):
        filename = stem + "_BUMP.dds"
        key = filename.lower()
        if key in seen or name_hash(filename.encode("ascii")) not in present:
            continue
        seen.add(key)
        found.append((filename, "RenderEffects"))
    return found


def collect_packages(packages: list[Path], found: dict[int, str], origins: dict[int, str]) -> tuple[int, int]:
    before = len(found)
    for path in packages:
        blob = path.read_bytes()
        for _digest, offset, size in parse_index(blob):
            for filename in payload_names(blob, offset, size):
                add_name(found, origins, filename, path.name)
    payload_added = len(found) - before
    for filename, source in structural_names(packages):
        add_name(found, origins, filename, source)
    return payload_added, len(found) - before


def collect(binaries: list[Path]) -> tuple[dict[int, str], dict[int, str]]:
    found: dict[int, str] = {}
    origins: dict[int, str] = {}
    for path in binaries:
        blob = path.read_bytes()
        seen: set[bytes] = set()
        for raw in iter_static_strings(blob):
            for form in name_forms(raw):
                if form in seen:
                    continue
                seen.add(form)
                label = display_name(form)
                if not label:
                    continue
                add_name(found, origins, label, path.name)
    return found, origins


def write_map(
    path: Path,
    found: dict[int, str],
    origins: dict[int, str],
    sources: list[Path],
) -> None:
    lines = [
        "# hash|filename",
        "# name_hash from Vietnam.exe 0x52D1F7: LFSR init 1, taps 0/1/21/31,",
        "# ASCII A-Z folded to a-z, bits taken LSB first.",
        "# Compatible with extract_dat.py --hash-map.",
        "# sources: " + ", ".join(item.name for item in sources),
    ]
    for digest in sorted(found):
        note = origins.get(digest, "")
        suffix = f"  # {note}" if "collision" in note else ""
        lines.append(f"{digest:08X}|{found[digest]}{suffix}")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def default_binaries(game: Path) -> list[Path]:
    names = [
        "Vietnam.dll",
        "Vietnam.exe",
        "Global.dll",
        "ConflictGlobal.exe",
    ]
    found = [game / name for name in names if (game / name).is_file()]
    found.extend(sorted(game.glob("Mission*.dll")))
    return found


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "binaries",
        nargs="*",
        type=Path,
        help="game DLL or EXE files to scan",
    )
    parser.add_argument(
        "--game",
        action="append",
        type=Path,
        default=[],
        help="game directory; scans Vietnam/Global binaries and Mission*.dll",
    )
    parser.add_argument(
        "-o",
        "--output",
        type=Path,
        default=Path("hash.map"),
        help="output map (default: hash.map)",
    )
    parser.add_argument(
        "--dat",
        action="append",
        type=Path,
        default=[],
        help="a .dat package, or a directory of packages, to read model and texture names from",
    )
    args = parser.parse_args()
    binaries = list(args.binaries)
    for game in args.game:
        binaries.extend(default_binaries(game))
    binaries = [path for path in binaries if path.is_file()]
    # Preserve order, drop duplicates.
    unique: list[Path] = []
    seen_path = set()
    for path in binaries:
        key = str(path.resolve()).lower()
        if key in seen_path:
            continue
        seen_path.add(key)
        unique.append(path)
    packages: list[Path] = []
    for item in args.dat:
        if item.is_dir():
            packages.extend(sorted(item.glob("*.dat")))
        elif item.is_file():
            packages.append(item)
    if not unique and not packages:
        parser.error("pass a DLL/EXE, --game <directory>, or --dat <package>")
    found, origins = collect(unique)
    payload_count, package_count = collect_packages(packages, found, origins)
    write_map(args.output, found, origins, unique + packages)
    print(f"wrote {len(found)} hashes to {args.output}")
    print(f"  payload names added: {payload_count}")
    print(f"  package names added: {package_count}")
    for path in unique:
        print(f"  scanned {path}")
    for path in packages:
        print(f"  read {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
