#!/usr/bin/env python3
"""Pure-Python GC/Switch DSP ADPCM (MHGU MCA) encode/decode for the P2.4 audio-pack pipeline.

Body format: 16-bit little-endian-ish 4-bit ADPCM blocks of 14 samples in 8 bytes (1 header byte: predictor<<4 |
exponent, then 7 bytes of high-nibble-first samples), 8 predictor pairs (`DSP_FILTERS`), prediction
`base = (a*h0 + b*h1 + 1024) >> 11`, reconstruction `y = clamp(base + q * (1 << exp), -32768, 32767)`.
MCA container: 0xD8-byte header (first 0x18 bytes magic/format/loop copied from a template; 0x18..0x38 predictor pairs;
0x08 body bytes; 0x0C duration seconds; 0x60 sample count; 0x64 sample rate; 0x70 sample count - 1; 0x78..0xD8 zero)
followed by the ADPCM body. Our encoder writes the standard DSP filters; the decoder honours the header's pairs so it can
also decode real game MCA streams.

Algorithm/reference: super-wzk/mhgu-mods crates/mhgu-resource/src/sound/adpcm.rs (MIT License, Copyright (c) 2026
super-wzk and mhgu-mods contributors) and MHGU_Voice_Tools exporter/core/encoder.py (header layout); see
tools/licenses/super-wzk-LICENSE.txt. This is an independent Python implementation for offline mod building.
"""
import struct

DSP_FILTERS = (
    (0, 0), (2048, 0), (3072, -1024), (4096, -2048),
    (1536, 0), (2560, -768), (3584, -1664), (1920, -256),
)
HEADER_SIZE = 0xD8  # 216 bytes (Voice Tools / real 15.arc MCA header)


def _clamp16(v: int) -> int:
    return -32768 if v < -32768 else 32767 if v > 32767 else v


def _decode_block(block: bytes, filters, h0: int, h1: int):
    head = block[0]
    pred = (head >> 4) & 7
    exp = head & 0x0F
    step = 1 << exp
    a, b = filters[pred]
    out = []
    for i in range(14):
        q = (block[1 + i // 2] >> (4 * (1 - i % 2))) & 0x0F
        if q >= 8:
            q -= 16
        base = (a * h0 + b * h1 + 1024) >> 11
        y = _clamp16(base + q * step)
        out.append(y)
        h0, h1 = y, h0
    return out, h0, h1


def decode(mca: bytes):
    """Decode an MCA byte string to (pcm_i16 list, sample_rate). Stops at the header's sample count (0x60) when valid."""
    if len(mca) < HEADER_SIZE:
        raise ValueError(f"MCA too short ({len(mca)} < {HEADER_SIZE})")
    hdr = mca[:HEADER_SIZE]
    n = struct.unpack_from("<I", hdr, 0x60)[0]
    rate = struct.unpack_from("<I", hdr, 0x64)[0] or 48000
    pairs = struct.unpack_from("<16h", hdr, 0x18)
    filters = [(pairs[2 * i], pairs[2 * i + 1]) for i in range(8)]
    if all(a == 0 and b == 0 for a, b in filters):
        filters = list(DSP_FILTERS)
    body = mca[HEADER_SIZE:]
    h0 = h1 = 0
    pcm = []
    for off in range(0, len(body) - 7, 8):
        samples, h0, h1 = _decode_block(body[off:off + 8], filters, h0, h1)
        pcm.extend(samples)
        if n and len(pcm) >= n:
            break
    if n:
        pcm = pcm[:n]
    return pcm, rate


def _encode_block(block, filters, history):
    """Return (best_data8, best_history, best_err) for one <=14-sample block (super-wzk algorithm)."""
    best = None
    for pred, (a, b) in enumerate(filters):
        h = history
        peak = 0
        for x in block:
            base = (a * h[0] + b * h[1] + 1024) >> 11
            d = abs(x - base)
            if d > peak:
                peak = d
            h = [x, h[0]]
        scale = 12
        for s in range(13):
            if peak <= 7 << s:
                scale = s
                break
        for exp in range(max(0, scale - 1), scale + 1):
            step = 1 << exp
            h = history
            data = bytearray(8)
            data[0] = (pred << 4) | exp
            err = 0
            for i, x in enumerate(block):
                base = (a * h[0] + b * h[1] + 1024) >> 11
                delta = x - base
                q = (delta + step // 2) // step
                if q < -8:
                    q = -8
                elif q > 7:
                    q = 7
                y = _clamp16(base + q * step)
                err += (x - y) ** 2
                data[1 + i // 2] |= (q & 0x0F) << (4 * (1 - i % 2))
                h = [y, h[0]]
            if best is None or err < best[0]:
                best = (err, bytes(data), h)
    return best[1], best[2], best[0]


def encode(pcm, rate: int = 48000, template: bytes = None) -> bytes:
    """Encode mono int16 PCM into an MCA byte string (0xD8 header + DSP ADPCM body)."""
    pcm = [int(x) for x in pcm]
    if not pcm:
        raise ValueError("empty PCM")
    n_orig = len(pcm)
    pad = (-n_orig) % 14
    if pad:
        pcm = pcm + [0] * pad
    n = len(pcm)
    body = bytearray()
    history = [0, 0]
    for off in range(0, n, 14):
        block = pcm[off:off + 14]
        data, history, _err = _encode_block(block, DSP_FILTERS, history)
        body += data
    if template is not None:
        if len(template) < HEADER_SIZE:
            raise ValueError("template MCA header too short")
        hdr = bytearray(template[:HEADER_SIZE])
    else:
        hdr = bytearray(HEADER_SIZE)
        hdr[:8] = bytes([2, 0, 0, 0, 1, 0, 0, 1])
        hdr[16:24] = bytes([0xE1, 7, 8, 2, 12, 3, 35, 0])
    struct.pack_into("<I", hdr, 0x08, len(body))
    struct.pack_into("<f", hdr, 0x0C, n / float(rate))
    for i, (a, b) in enumerate(DSP_FILTERS):
        struct.pack_into("<hh", hdr, 0x18 + 4 * i, a, b)
    struct.pack_into("<I", hdr, 0x60, n)
    struct.pack_into("<I", hdr, 0x64, rate)
    struct.pack_into("<I", hdr, 0x68, 0)
    struct.pack_into("<I", hdr, 0x6C, 0)
    struct.pack_into("<I", hdr, 0x70, n - 1)
    struct.pack_into("<I", hdr, 0x74, 0)
    hdr[0x78:0xD8] = bytes(0x60)
    return bytes(hdr) + bytes(body)


def snr_db(ref, test) -> float:
    """Signal-to-noise ratio (dB) between two equal-ish PCM lists (shorter length), for tests/reports."""
    m = min(len(ref), len(test))
    if not m:
        return float("-inf")
    sig = sum(float(ref[i]) ** 2 for i in range(m))
    err = sum((float(ref[i]) - float(test[i])) ** 2 for i in range(m))
    if err <= 0:
        return float("inf")
    if sig <= 0:
        return float("-inf")
    import math
    return 10.0 * math.log10(sig / err)
