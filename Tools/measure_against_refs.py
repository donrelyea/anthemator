#!/usr/bin/env python3
"""Compare synthesized dry renders with private reference recordings.

Reference audio must stay outside the repository. Pass the reference folder
and the render folder on the command line.
"""
import math
import sys
from pathlib import Path

import numpy as np
import soundfile as sf


def load_mono(path):
    data, sr = sf.read(str(path), always_2d=True)
    return data.mean(axis=1).astype(np.float64), sr


def onset_index(x, sr):
    win = max(8, int(0.005 * sr))
    hop = max(1, int(0.001 * sr))
    peaks = []
    for i in range(0, max(1, len(x) - win), hop):
        peaks.append(math.sqrt(float(np.mean(x[i : i + win] ** 2)) + 1e-20))
    peaks = np.array(peaks)
    thr = 0.08 * float(peaks.max())
    return int(np.argmax(peaks > thr)) * hop


def spectrum(x, sr, start_s, dur_s):
    a = int(start_s * sr)
    b = min(len(x), int((start_s + dur_s) * sr))
    sl = x[a:b]
    if len(sl) < 64:
        return None
    w = np.hanning(len(sl))
    spec = np.abs(np.fft.rfft(sl * w))
    freqs = np.fft.rfftfreq(len(sl), 1.0 / sr)
    return freqs, spec


def centroid(freqs, spec):
    p = spec * spec
    return float((freqs * p).sum() / (float(p.sum()) + 1e-20))


def hf_ratio(freqs, spec):
    hi = float((spec[(freqs >= 2000) & (freqs < 12000)] ** 2).sum()) + 1e-20
    lo = float((spec[(freqs >= 60) & (freqs < 2000)] ** 2).sum()) + 1e-20
    return 10.0 * math.log10(hi / lo)


def rel_level(x, sr, onset, dt):
    def level(t):
        a = int(t * sr)
        b = min(len(x), a + int(0.02 * sr))
        if b <= a:
            return None
        return math.sqrt(float(np.mean(x[a:b] ** 2)) + 1e-20)

    ref = level(onset / sr + 0.05)
    val = level(onset / sr + dt)
    if ref is None or val is None or onset / sr + dt > len(x) / sr:
        return None
    return 20.0 * math.log10(val / ref)


def measure(path):
    x, sr = load_mono(path)
    onset = onset_index(x, sr)
    t0 = onset / sr
    att = spectrum(x, sr, t0, 0.030)
    sus = spectrum(x, sr, t0 + 0.100, 0.500)
    return {
        "atk_cent": centroid(*att) if att else None,
        "sus_cent": centroid(*sus) if sus else None,
        "atk_hf": hf_ratio(*att) if att else None,
        "sus_hf": hf_ratio(*sus) if sus else None,
        "rel_1": rel_level(x, sr, onset, 1.0),
        "rel_2": rel_level(x, sr, onset, 2.0),
    }


def fmt(v):
    return "n/a" if v is None else f"{v:.1f}"


def main():
    if len(sys.argv) < 3:
        print("usage: measure_against_refs.py REF_DIR RENDER_DIR")
        return 2
    refs = Path(sys.argv[1])
    renders = Path(sys.argv[2])
    pairs = [
        ("bridge E2", refs / "05_bridge-humbucker_idmt-ibanez-rg2820/RG_ibanez-rg2820-bridgeHU_open-E2_lowE-string.wav", renders / "dry-bridge-open-40.wav"),
        ("bridge A2", refs / "05_bridge-humbucker_idmt-ibanez-rg2820/RG_ibanez-rg2820-bridgeHU_open-A2_A-string.wav", renders / "dry-bridge-open-45.wav"),
        ("bridge D3", refs / "04_bridge-pickup_les-paul-style_guitar-techs-P1/P1_ibanez-pf300-bridge_open-D3_D-string.wav", renders / "dry-bridge-open-50.wav"),
        ("bridge G3", refs / "05_bridge-humbucker_idmt-ibanez-rg2820/RG_ibanez-rg2820-bridgeHU_open-G3_G-string.wav", renders / "dry-bridge-open-55.wav"),
        ("bridge E4", refs / "04_bridge-pickup_les-paul-style_guitar-techs-P1/P1_ibanez-pf300-bridge_open-E4_highE-string.wav", renders / "dry-bridge-open-64.wav"),
        ("held-out bridge B3", refs / "05_bridge-humbucker_idmt-ibanez-rg2820/RG_ibanez-rg2820-bridgeHU_open-B3_B-string.wav", renders / "dry-bridge-heldout-B3.wav"),
        ("held-out bridge Am", refs / "05_bridge-humbucker_idmt-ibanez-rg2820/RG_ibanez-rg2820-bridgeHU_open-chord_A-minor.wav", renders / "dry-bridge-heldout-Am.wav"),
        ("neck A2", refs / "03_neck-pickup_light-strings_guitar-techs-P2/P2_evh-wolfgang-neck_open-A2_A-string.wav", renders / "dry-neck-open-45.wav"),
        ("neck D3", refs / "03_neck-pickup_light-strings_guitar-techs-P2/P2_evh-wolfgang-neck_open-D3_D-string.wav", renders / "dry-neck-open-50.wav"),
        ("held-out neck B3", refs / "03_neck-pickup_light-strings_guitar-techs-P2/P2_evh-wolfgang-neck_open-B3_B-string.wav", renders / "dry-neck-heldout-B3.wav"),
        ("LP A2", refs / "02_gibson-les-paul_idmt/LP_gibson-les-paul_open-A2_A-string.wav", renders / "dry-bridge-open-45.wav"),
    ]
    print(f"{'item':22} {'ref susC':>8} {'syn susC':>8} {'ref susHF':>9} {'syn susHF':>9} {'ref r1':>7} {'syn r1':>7}")
    for name, ref, syn in pairs:
        if not ref.exists() or not syn.exists():
            print(f"{name:22} missing")
            continue
        a = measure(ref)
        b = measure(syn)
        print(
            f"{name:22} {fmt(a['sus_cent']):>8} {fmt(b['sus_cent']):>8} "
            f"{fmt(a['sus_hf']):>9} {fmt(b['sus_hf']):>9} {fmt(a['rel_1']):>7} {fmt(b['rel_1']):>7}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
