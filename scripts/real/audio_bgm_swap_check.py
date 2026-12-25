#!/usr/bin/env python3
"""Compare MHGU_AUDIO_WAV captures to verify game audio picks up an overlay BGM replacement (Bherna/village BGM swap).

Background: village/map BGM files under romfs/nativeNX/sound/bgm/map/v0*/wav/*.opus use a game-specific container (no
OggS/OpusHead), so raw ffmpeg Opus files do not decode; copying another game-format BGM file over them in a runtime mod's
romfs does. This script compares captured audio (MHGU_AUDIO_WAV, 48 kHz float stereo) for a baseline run, a swapped-BGM
run and (optionally) a second baseline run, over a chosen steady time window, and prints RMS, band energy fractions,
log-spectrum correlation and RMS-envelope correlation. Baseline-vs-baseline should be near-identical; a swapped BGM should
differ in band balance/envelope while the menu SFX remain.

usage: audio_bgm_swap_check.py <baseline.wav> <swapped.wav> [<baseline2.wav>] [--start 21 --end 36]
"""
import argparse
import struct
import sys
from pathlib import Path

try:
    import numpy as np
except ImportError:  # pragma: no cover
    print("numpy is required for this probe (pip install numpy)", file=sys.stderr)
    sys.exit(2)

WIN = 16384
HOP = 8192


def load(path):
    d = Path(path).read_bytes()
    i = d.find(b"data")
    if i < 0 or d[:4] != b"RIFF":
        raise ValueError(f"{path}: not a WAVE file")
    n = struct.unpack_from("<I", d, i + 4)[0]
    x = np.frombuffer(d[i + 8:i + 8 + n], dtype="<f4").reshape(-1, 2)
    return x.mean(axis=1)


def spectra(y):
    w = np.hanning(WIN)
    out = []
    for s in range(0, len(y) - WIN, HOP):
        out.append(np.abs(np.fft.rfft(y[s:s + WIN] * w)) ** 2)
    return np.mean(out, axis=0), np.fft.rfftfreq(WIN, 1 / 48000)


def stats(y, t0, t1):
    seg = y[int(t0 * 48000):int(t1 * 48000)]
    s, f = spectra(seg)
    bands = [(60, 250), (250, 1000), (1000, 4000), (4000, 12000)]
    frac = [float(s[(f >= lo) & (f < hi)].sum() / s.sum()) for lo, hi in bands]
    env = np.array([float(np.sqrt(np.mean(seg[i:i + 4800] ** 2))) for i in range(0, len(seg) - 4800, 4800)])
    return {"rms": float(np.sqrt(np.mean(seg ** 2))), "bands": frac, "spec": s, "env": env}


def corr(a, b):
    m = min(len(a), len(b))
    if m < 2:
        return float("nan")
    return float(np.corrcoef(a[:m], b[:m])[0, 1])


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("baseline")
    ap.add_argument("swapped")
    ap.add_argument("baseline2", nargs="?")
    ap.add_argument("--start", type=float, default=21.0)
    ap.add_argument("--end", type=float, default=36.0)
    a = ap.parse_args(argv)
    yb, ys = load(a.baseline), load(a.swapped)
    yb2 = load(a.baseline2) if a.baseline2 else None
    sb, ss = stats(yb, a.start, a.end), stats(ys, a.start, a.end)
    sb2 = stats(yb2, a.start, a.end) if yb2 is not None else None
    print(f"window {a.start:.0f}-{a.end:.0f}s; captures: baseline {len(yb)/48000:.2f}s swapped {len(ys)/48000:.2f}s"
          + (f" baseline2 {len(yb2)/48000:.2f}s" if yb2 is not None else ""))
    for label, st in [("baseline", sb), ("swapped", ss)] + ([("baseline2", sb2)] if sb2 else []):
        print(f"{label:9s} rms={st['rms']:.4f} bands[60-250,250-1k,1k-4k,4k-12k]={[round(v, 3) for v in st['bands']]}")
    print("band fractions differ baseline-vs-swapped:", [round(s - b, 3) for b, s in zip(sb["bands"], ss["bands"])])
    m = np.fft.rfftfreq(WIN, 1 / 48000) > 60
    print("log-spectrum corr baseline-vs-swapped:", round(float(np.corrcoef(np.log(sb["spec"][m] + 1e-9), np.log(ss["spec"][m] + 1e-9))[0, 1]), 3))
    print("RMS-envelope corr baseline-vs-swapped:", round(corr(sb["env"], ss["env"]), 3))
    if sb2:
        print("log-spectrum corr baseline-vs-baseline2:", round(float(np.corrcoef(np.log(sb["spec"][m] + 1e-9), np.log(sb2["spec"][m] + 1e-9))[0, 1]), 3))
        print("RMS-envelope corr baseline-vs-baseline2:", round(corr(sb["env"], sb2["env"]), 3))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
