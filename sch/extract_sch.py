#!/usr/bin/env python3
"""Extract audio from Pivotal Conflict: Vietnam .sch sound caches.

Package layout (little-endian, PC):

    SCH\\0 u32 size
    repeated chunks: char magic[4], u32 payload_size, payload

Chunk magics
    PFSM  embedded one-shot sample (no filename in the package)
    PFST  external music stream, filename stored in the chunk
    IMUS  external interactive music, filename stored in the chunk
    BANK  sound-event table, not audio

PFSM payload
    i32  language   -1 = shared, 0..4 = English/French/German/Spanish/Italian
    u32  resource_id
    u32  audio_size
    u16  sample_rate
    u8   codec      4 = Pivotal PS-ADPCM, 16-byte frames, mono
    u8   name_size  0xCC means "no name"
    u8   audio[audio_size]

PFST payload (Conflict: Vietnam PC)
    i32  language
    u32  resource_id
    u32  channel_size     byte offset of this stream inside a shared bigfile
    u16  field_e
    u16  field_10
    u8   channels_flag    4 = stereo hint used by the game
    u8   name_length
    u32  field_14         low 16 bits are 0xCCCC on this build
    char name[name_length]  NUL-terminated, e.g. data\\sound\\English\\....psf

IMUS payload
    u32  resource_id
    u8   name_length
    u8   segment_count
    u16  0xCCCC
    char name[name_length]
    then a small segment table (not a copy of the audio)

PFSM audio is Pivotal PS-ADPCM: 16-byte frames, 1 filter byte + 30 nibbles
(30 samples), low nibble first, float predictor. There is no sample name in
the SCH for these chunks, so they are written as R<resource_id>[_L<lang>].wav.

PFST and IMUS do not contain samples. They name an external .psf. PSF\\x60 /
PSF1 files are segment tables; PSF\\x81 / PSF\\x01 / PSF\\x80 are the actual
ADPCM (stereo interleaved every 16 bytes when the flag says so). Those files
are copied under their real relative path and also decoded to wav.
"""

from __future__ import annotations

import argparse
import json
import os
import struct
import sys
import wave
from dataclasses import dataclass, field

LANG = {
    -1: None,
    0: "English",
    1: "French",
    2: "German",
    3: "Spanish",
    4: "Italian",
}

COEFS = (
    (0.0, 0.0),
    (0.9375, 0.0),
    (1.796875, -0.8125),
    (1.53125, -0.859375),
    (1.90625, -0.9375),
    (0.46875, 0.0),
    (0.8984375, -0.40625),
    (0.765625, -0.4296875),
    (0.953125, -0.46875),
    (0.234375, 0.0),
    (0.44921875, -0.203125),
    (0.3828125, -0.21484375),
    (0.4765625, -0.234375),
    (0.5, -0.9375),
    (0.234375, -0.9375),
    (0.109375, -0.9375),
)
NIBBLE = (0, 1, 2, 3, 4, 5, 6, 7, -8, -7, -6, -5, -4, -3, -2, -1)
FRAME = 16
RATE_TABLE = {3763: 44100, 1365: 16000, 940: 11050, 460: 5000}


@dataclass
class Chunk:
    offset: int
    magic: str
    payload_off: int
    payload_size: int


@dataclass
class Pfsm:
    chunk: Chunk
    lang: int
    res_id: int
    sample_rate: int
    codec: int
    audio_off: int
    audio_size: int


@dataclass
class NamedRef:
    kind: str
    chunk: Chunk
    lang: int
    res_id: int
    name: str
    channel_size: int = 0
    sample_rate: int = 0
    channels_flag: int = 0
    segment_count: int = 0


@dataclass
class Bank:
    chunk: Chunk
    event_ids: list[int] = field(default_factory=list)
    header_u16: list[int] = field(default_factory=list)


def _u32(buf: bytes, off: int) -> int:
    return struct.unpack_from("<I", buf, off)[0]


def _i32(buf: bytes, off: int) -> int:
    return struct.unpack_from("<i", buf, off)[0]


def _u16(buf: bytes, off: int) -> int:
    return struct.unpack_from("<H", buf, off)[0]


def cstring(buf: bytes, off: int, length: int) -> str:
    raw = buf[off:off + length]
    end = raw.find(b"\x00")
    if end >= 0:
        raw = raw[:end]
    return raw.decode("latin1", errors="replace")


def iter_chunks(data: bytes) -> tuple[int, list[Chunk]]:
    if len(data) < 8:
        raise ValueError("file is shorter than an SCH header")
    skip = 0
    if data[:4] == b"HDRS":
        skip = 0x0E
    if data[skip:skip + 4] != b"SCH\x00":
        raise ValueError(f"not an SCH file, magic {data[:4]!r}")
    declared = _u32(data, skip + 4)
    pos = skip + 8
    end = min(len(data), skip + 8 + declared) if declared else len(data)
    # The size field covers the chunks. A few builds pad the file; stop at EOF.
    if end < pos or end > len(data):
        end = len(data)
    chunks: list[Chunk] = []
    while pos + 8 <= end:
        magic = data[pos:pos + 4].decode("latin1")
        size = _u32(data, pos + 4)
        payload = pos + 8
        if size > end - payload:
            raise ValueError(f"chunk {magic!r} at {pos:#x} overruns the file ({size})")
        chunks.append(Chunk(pos, magic, payload, size))
        pos = payload + size
    return skip, chunks


def parse_pfsm(data: bytes, chunk: Chunk) -> Pfsm:
    p = chunk.payload_off
    if chunk.payload_size < 16:
        raise ValueError(f"PFSM at {chunk.offset:#x} is too small")
    lang = _i32(data, p)
    res_id = _u32(data, p + 4)
    audio_size = _u32(data, p + 8)
    rate = _u16(data, p + 12)
    codec = data[p + 14]
    audio_off = p + 16
    available = chunk.payload_size - 16
    if audio_size > available:
        audio_size = available
    return Pfsm(chunk, lang, res_id, rate, codec, audio_off, audio_size)


def parse_pfst(data: bytes, chunk: Chunk) -> NamedRef:
    p = chunk.payload_off
    lang = _i32(data, p)
    res_id = _u32(data, p + 4)
    channel_size = _u32(data, p + 8)
    rate = _u16(data, p + 12)
    flag = data[p + 18]
    name_len = data[p + 19]
    name = cstring(data, p + 24, name_len)
    return NamedRef("PFST", chunk, lang, res_id, name, channel_size, rate, flag)


def parse_imus(data: bytes, chunk: Chunk) -> NamedRef:
    p = chunk.payload_off
    res_id = _u32(data, p)
    name_len = data[p + 4]
    segs = data[p + 5]
    name = cstring(data, p + 8, name_len)
    return NamedRef("IMUS", chunk, -1, res_id, name, segment_count=segs)


def parse_bank(data: bytes, chunk: Chunk) -> Bank:
    blob = data[chunk.payload_off:chunk.payload_off + chunk.payload_size]
    bank = Bank(chunk)
    # Event records are 44 bytes and start at the first plausible resource id.
    # The leading u16 list is a sorted event-id index, not audio.
    rec = 44
    start = None
    for i in range(0, max(0, len(blob) - rec) + 1, 2):
        if (len(blob) - i) % rec == 0 and i >= 8:
            start = i
            break
    if start is None:
        bank.header_u16 = list(struct.unpack_from("<" + "H" * (len(blob) // 2), blob))
        return bank
    bank.header_u16 = list(struct.unpack_from("<" + "H" * (start // 2), blob))
    for i in range(start, len(blob) - rec + 1, rec):
        bank.event_ids.append(_u32(blob, i))
    return bank


def decode_pivotal(data: bytes, channels: int = 1) -> list[int]:
    """Decode Pivotal PS-ADPCM. Stereo is interleaved every 16 bytes."""
    if channels < 1:
        return []
    frame_span = FRAME * channels
    total = (len(data) // frame_span) * 30
    out = [0] * (total * channels)
    hist = [[0, 0] for _ in range(channels)]
    frames = len(data) // frame_span
    for frame_i in range(frames):
        base = frame_i * frame_span
        for ch in range(channels):
            frame = data[base + ch * FRAME:base + (ch + 1) * FRAME]
            if len(frame) < FRAME:
                break
            coef = frame[0] >> 4
            shift = frame[0] & 0x0F
            if coef > 5:
                coef = 5
            if shift > 12:
                shift = 12
            shift = 20 - shift
            c0, c1 = COEFS[coef]
            h1, h2 = hist[ch]
            sample_at = frame_i * 30 * channels + ch
            for i in range(30):
                nibbles = frame[1 + (i >> 1)]
                nibble = NIBBLE[(nibbles >> 4) & 0x0F] if (i & 1) else NIBBLE[nibbles & 0x0F]
                sample = nibble << shift
                sample = sample + int((c0 * h1 + c1 * h2) * 256.0)
                sample >>= 8
                h2 = h1
                h1 = sample
                if sample > 32767:
                    sample = 32767
                elif sample < -32768:
                    sample = -32768
                out[sample_at + i * channels] = sample
            hist[ch] = [h1, h2]
    return out


def write_wav(path: str, samples: list[int], rate: int, channels: int) -> None:
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as wf:
        wf.setnchannels(channels)
        wf.setsampwidth(2)
        wf.setframerate(rate if rate > 0 else 44100)
        wf.writeframes(struct.pack("<" + "h" * len(samples), *samples))


def safe_name(name: str) -> str:
    name = name.replace("/", "\\").replace(":", "_")
    parts = []
    for part in name.split("\\"):
        cleaned = "".join(ch if ch not in '<>:"|?*' else "_" for ch in part).strip(" .")
        if cleaned in ("", ".", ".."):
            cleaned = "_"
        parts.append(cleaned)
    return os.path.join(*parts)


def pfsm_filename(sample: Pfsm, used: dict[str, int]) -> str:
    lang = LANG.get(sample.lang)
    stem = f"R{sample.res_id:08X}"
    if lang:
        stem += f"_L{sample.lang}_{lang}"
    elif sample.lang >= 0:
        stem += f"_L{sample.lang}"
    name = stem + ".wav"
    n = used.get(name, 0)
    used[name] = n + 1
    if n:
        name = f"{stem}_{n}.wav"
    return name


def psf_rate_and_channels(header: bytes) -> tuple[int, int, int, int]:
    """Return sample_rate, channels, data_offset, data_size for a PSF single."""
    if len(header) < 8 or header[:3] != b"PSF":
        raise ValueError("not a PSF single")
    flags = header[3]
    config = _u32(header, 4)
    if flags in (0x80, 0x81, 0x01):
        channels = 1 if flags == 0x01 else 2
        interleave = 16
        data_off = 8
    elif flags in (0xC0, 0x40, 0xA1, 0x21):
        channels = 1 if flags in (0x21, 0x40) else 2
        interleave = 16
        data_off = 8
    else:
        channels = 2
        interleave = 16
        data_off = 8
    rate_value = (config >> 20) & 0xFFF
    rate = RATE_TABLE.get(rate_value, int(rate_value * 11.72) or 44100)
    blocks = config & 0xFFFFF
    data_size = blocks * interleave * channels
    return rate, channels, data_off, data_size


def decode_psf_single(blob: bytes) -> tuple[list[int], int, int]:
    rate, channels, data_off, data_size = psf_rate_and_channels(blob)
    audio = blob[data_off:data_off + data_size]
    if len(audio) < FRAME * channels:
        audio = blob[data_off:]
    return decode_pivotal(audio, channels), rate, channels


def psf_segment_table(blob: bytes) -> list[int] | None:
    """Return unique audio offsets from a PSF\\x60 / PSF1 transition table.

    Entry 0 is the table itself (offset 0). Later entries point at PSF singles.
    """
    if len(blob) < 8 or blob[:4] not in (b"PSF\x60", b"PSF1"):
        return None
    count = _i32(blob, 4)
    table_end = 8 + count * 12
    if count < 1 or count > 4096 or table_end > len(blob):
        return None
    offsets = []
    for i in range(count):
        off = _u32(blob, 8 + i * 12)
        if off == 0:
            continue
        if off >= len(blob) or blob[off:off + 3] != b"PSF":
            return None
        offsets.append(off)
    if not offsets:
        return None
    return sorted(set(offsets))


def decode_psf_file(blob: bytes) -> tuple[list[int], int, int]:
    offsets = psf_segment_table(blob)
    if not offsets:
        return decode_psf_single(blob)
    pieces: list[int] = []
    rate = 44100
    channels = 1
    bounds = offsets + [len(blob)]
    for i, off in enumerate(offsets):
        samples, rate, channels = decode_psf_single(blob[off:bounds[i + 1]])
        pieces.extend(samples)
    return pieces, rate, channels


def resolve_external(sch_path: str, name: str) -> str | None:
    rel = name.replace("/", "\\")
    roots = [
        os.path.dirname(os.path.abspath(sch_path)),
        os.getcwd(),
    ]
    # Conflict: Vietnam keeps Data\\ next to the exe, while the stored path is data\\sound\\...
    for root in roots:
        direct = os.path.join(root, rel)
        if os.path.isfile(direct):
            return direct
        # case-insensitive walk of the relative path
        cur = root
        ok = True
        for part in rel.split("\\"):
            if not part:
                continue
            try:
                entries = os.listdir(cur)
            except OSError:
                ok = False
                break
            match = next((e for e in entries if e.lower() == part.lower()), None)
            if match is None:
                ok = False
                break
            cur = os.path.join(cur, match)
        if ok and os.path.isfile(cur):
            return cur
    return None


def extract_file(path: str, out_dir: str, decode_streams: bool) -> dict:
    data = open(path, "rb").read()
    _skip, chunks = iter_chunks(data)
    stem = os.path.splitext(os.path.basename(path))[0]
    dest = os.path.join(out_dir, stem)
    os.makedirs(dest, exist_ok=True)
    used: dict[str, int] = {}
    report = {
        "file": path,
        "chunks": {},
        "pfsm": 0,
        "pfst": 0,
        "imus": 0,
        "bank": 0,
        "wav": 0,
        "copied": 0,
        "missing": [],
    }
    for chunk in chunks:
        report["chunks"][chunk.magic] = report["chunks"].get(chunk.magic, 0) + 1

    copied_psf: set[str] = set()
    for chunk in chunks:
        if chunk.magic == "PFSM":
            sample = parse_pfsm(data, chunk)
            if sample.codec not in (4, 0xCC) and sample.audio_size == 0:
                continue
            samples = decode_pivotal(data[sample.audio_off:sample.audio_off + sample.audio_size], 1)
            name = pfsm_filename(sample, used)
            write_wav(os.path.join(dest, "pfsm", name), samples, sample.sample_rate, 1)
            report["pfsm"] += 1
            report["wav"] += 1
        elif chunk.magic == "PFST":
            ref = parse_pfst(data, chunk)
            report["pfst"] += 1
            _export_ref(path, dest, ref, decode_streams, copied_psf, report)
        elif chunk.magic == "IMUS":
            ref = parse_imus(data, chunk)
            report["imus"] += 1
            _export_ref(path, dest, ref, decode_streams, copied_psf, report)
        elif chunk.magic == "BANK":
            bank = parse_bank(data, chunk)
            report["bank"] += 1
            bank_dir = os.path.join(dest, "bank")
            os.makedirs(bank_dir, exist_ok=True)
            bank_path = os.path.join(bank_dir, f"bank_{chunk.offset:08X}.json")
            with open(bank_path, "w", encoding="utf-8") as fh:
                json.dump(
                    {
                        "offset": chunk.offset,
                        "size": chunk.payload_size,
                        "index_u16": bank.header_u16,
                        "event_ids": [f"0x{i:08X}" for i in bank.event_ids],
                    },
                    fh,
                    indent=2,
                )
        else:
            raw_dir = os.path.join(dest, "unknown")
            os.makedirs(raw_dir, exist_ok=True)
            raw_path = os.path.join(raw_dir, f"{chunk.offset:08X}_{chunk.magic.encode('latin1').hex()}.bin")
            with open(raw_path, "wb") as fh:
                fh.write(data[chunk.payload_off:chunk.payload_off + chunk.payload_size])
    with open(os.path.join(dest, "manifest.json"), "w", encoding="utf-8") as fh:
        json.dump(report, fh, indent=2)
    return report


def _export_ref(sch_path: str, dest: str, ref: NamedRef, decode_streams: bool,
                copied: set[str], report: dict) -> None:
    src = resolve_external(sch_path, ref.name) if ref.name else None
    rel = safe_name(ref.name) if ref.name else f"{ref.kind}_{ref.res_id:08X}.bin"
    target = os.path.join(dest, "streams", rel)
    key = os.path.normcase(src or ref.name)
    if src and key not in copied:
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with open(src, "rb") as fh, open(target, "wb") as out:
            out.write(fh.read())
        copied.add(key)
        report["copied"] += 1
        if decode_streams:
            blob = open(src, "rb").read()
            try:
                samples, rate, channels = decode_psf_file(blob)
            except ValueError as exc:
                report["missing"].append(f"{ref.name}: decode failed ({exc})")
                return
            wav_path = os.path.splitext(target)[0] + ".wav"
            write_wav(wav_path, samples, rate, channels)
            report["wav"] += 1
    elif not src:
        report["missing"].append(ref.name or f"{ref.kind}#{ref.res_id:08X}")


def scan_file(path: str) -> dict:
    data = open(path, "rb").read()
    _skip, chunks = iter_chunks(data)
    counts: dict[str, int] = {}
    names = []
    for chunk in chunks:
        counts[chunk.magic] = counts.get(chunk.magic, 0) + 1
        if chunk.magic == "PFST":
            names.append(parse_pfst(data, chunk).name)
        elif chunk.magic == "IMUS":
            names.append(parse_imus(data, chunk).name)
    return {"file": os.path.basename(path), "size": len(data), "chunks": counts, "names": names}


def main(argv: list[str] | None = None) -> int:
    here = os.path.dirname(os.path.abspath(__file__))
    parser = argparse.ArgumentParser(description="Extract audio from Conflict: Vietnam SCH packages")
    parser.add_argument("inputs", nargs="*", help="SCH files or a directory. Default: every .sch next to this script's parent")
    parser.add_argument("-o", "--out", default=os.path.join(here, "out"), help="output directory (default: sch/out)")
    parser.add_argument("--scan", action="store_true", help="print the chunk map and stored names, do not write audio")
    parser.add_argument("--no-stream-wav", action="store_true", help="copy external .psf files but do not decode them")
    args = parser.parse_args(argv)

    inputs = args.inputs
    if not inputs:
        parent = os.path.dirname(here)
        inputs = sorted(
            os.path.join(parent, name)
            for name in os.listdir(parent)
            if name.lower().endswith(".sch")
        )
    files: list[str] = []
    for item in inputs:
        if os.path.isdir(item):
            files.extend(
                os.path.join(item, name)
                for name in sorted(os.listdir(item))
                if name.lower().endswith(".sch")
            )
        else:
            files.append(item)
    if not files:
        print("no .sch files", file=sys.stderr)
        return 1

    if args.scan:
        for path in files:
            info = scan_file(path)
            print(f"{info['file']}  {info['size']} bytes  {info['chunks']}")
            for name in info["names"]:
                print(f"  {name}")
        return 0

    for path in files:
        print(f"extract {path}")
        report = extract_file(path, args.out, decode_streams=not args.no_stream_wav)
        print(
            f"  PFSM {report['pfsm']}  PFST {report['pfst']}  IMUS {report['imus']}  "
            f"BANK {report['bank']}  wav {report['wav']}  psf {report['copied']}  "
            f"missing {len(report['missing'])}"
        )
        for name in report["missing"][:8]:
            print(f"  missing {name}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
