#!/usr/bin/env python3
"""Encode 48 kHz stereo PCM16 WAV to GU's fixed-frame Switch Opus, not Ogg.
Wrapper layout: mhgu-mods/tools/mh4u-resource/src/opus.rs (MIT, licenses/super-wzk-LICENSE.txt).
"""
import argparse
import ctypes as c
from ctypes.util import find_library
import os
from pathlib import Path
import struct
import sys
import wave

RATE, SAMPLES, PACKET = 48000, 960, 240
FRAME = PACKET + 8


def library():
    name = os.getenv('MHGU_LIBOPUS') or find_library('opus') or find_library('libopus-0')
    if not name:
        raise OSError('libopus not found; set MHGU_LIBOPUS to the library path')
    lib = c.CDLL(name)
    lib.opus_encoder_create.restype = c.c_void_p
    lib.opus_encoder_create.argtypes = [c.c_int, c.c_int, c.c_int, c.POINTER(c.c_int)]
    lib.opus_encoder_ctl.argtypes = [c.c_void_p, c.c_int]  # remaining argument is variadic
    lib.opus_encode.argtypes = [c.c_void_p, c.c_void_p, c.c_int, c.c_void_p, c.c_int]
    lib.opus_encoder_destroy.argtypes = [c.c_void_p]
    lib.opus_encoder_destroy.restype = None
    return lib


def encode(wav, loop=None):
    if sys.byteorder != 'little':
        raise ValueError('little-endian PCM host required')
    with wave.open(str(wav), 'rb') as src:
        if (src.getframerate(), src.getnchannels(), src.getsampwidth()) != (RATE, 2, 2):
            raise ValueError('expected 48000 Hz stereo PCM16 WAV')
        count = src.getnframes()
        if not 0 < count <= 0xffffffff:
            raise ValueError('empty or oversized WAV')
        start, end = (0xffffffff, 0xffffffff) if loop is None else loop
        if loop is not None and not 0 <= start <= end - SAMPLES <= count - SAMPLES:
            raise ValueError('loop must span at least 960 samples within the WAV')
        lib = library()
        err = c.c_int()
        enc = lib.opus_encoder_create(RATE, 2, 2051, c.byref(err))  # restricted low delay
        if not enc:
            raise ValueError(f'opus_encoder_create: {err.value}')
        try:
            delay = c.c_int()
            for key, value in ((4002, 96000), (4006, 0), (4027, c.byref(delay))):
                if lib.opus_encoder_ctl(enc, key, value) != 0:
                    raise ValueError(f'opus_encoder_ctl: {key}')
            if delay.value != 120:
                raise ValueError(f'unexpected low-delay pre-skip {delay.value}')
            frames = (count + delay.value + SAMPLES - 1) // SAMPLES
            out = bytearray(struct.pack('<10I8s', count, 2, start, end, FRAME, 0, 0, 0x30,
                                        0x02c17700, 4, bytes.fromhex('e10708020b3a3700')))
            out += struct.pack('<IIBBH4IHHII', 0x80000001, 0x18, 0, 2, PACKET, RATE, 0x20,
                               0, 0, delay.value, 0, 0x80000004, frames * FRAME)
            buf, final = c.create_string_buffer(PACKET), c.c_uint32()
            for i in range(frames):
                pcm = src.readframes(SAMPLES)
                if len(pcm) != 4 * max(0, min(SAMPLES, count - i * SAMPLES)):
                    raise ValueError('truncated WAV')
                size = lib.opus_encode(enc, pcm.ljust(SAMPLES * 4, b'\0'), SAMPLES, buf, PACKET)
                if size != PACKET or lib.opus_encoder_ctl(enc, 4031, c.byref(final)) != 0:
                    raise ValueError(f'bad Opus frame {i} (size={size})')
                out += struct.pack('>II', size, final.value) + buf.raw
            return out
        finally:
            lib.opus_encoder_destroy(enc)


def patch_stqr(bank, index, stream):
    """Update just one v8 wave row in a copy, preserving request IDs and paths."""
    if len(bank) < 0x24 or bank[:4] != b'STQR' or struct.unpack_from('<I', bank, 4)[0] != 8:
        raise ValueError('expected STQR v8')
    count = struct.unpack_from('<I', bank, 8)[0]
    offset = struct.unpack_from('<I', bank, 0x20)[0]
    if not 0 <= index < count or offset < 0x38 or offset + count * 36 > len(bank):
        raise ValueError('invalid STQR wave table/index')
    n, channels, start, end = struct.unpack_from('<4I', stream)
    result = bytearray(bank)
    struct.pack_into('<6I', result, offset + 36 * index + 4, len(stream), n, channels, RATE, start, end)
    return result


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('wav', type=Path)
    ap.add_argument('output', type=Path)
    ap.add_argument('--loop', nargs=2, type=int, metavar=('START', 'END'), help='samples, end exclusive')
    ap.add_argument('--stqr', nargs=3, metavar=('SOURCE', 'INDEX', 'NEW_BANK'))
    args = ap.parse_args()
    try:
        data = encode(args.wav, args.loop)
        files = [(args.output, data)]
        if args.stqr:
            source, idx, output = args.stqr
            files.append((Path(output), patch_stqr(Path(source).read_bytes(), int(idx), data)))
        if len({p.resolve() for p, _ in files}) != len(files) or any(p.exists() for p, _ in files):
            raise ValueError('output paths must be new and distinct')
        created = []
        try:
            for path, buf in files:
                with path.open('xb') as f:
                    created.append(path)
                    f.write(buf)
        except BaseException:
            for path in created:
                path.unlink(missing_ok=True)
            raise
        print(f'{args.output}: {len(data)} bytes, {(len(data) - 0x58) // FRAME} frames')
    except (ValueError, OSError, wave.Error, EOFError, AttributeError) as exc:
        ap.error(str(exc))


if __name__ == '__main__':
    main()
