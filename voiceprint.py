import threading
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent
DB = ROOT / "data" / "voiceprints.npz"
SIMILAR = 0.90
PITCH_SIGMA = 30.0
PITCH_STD_SIGMA = 40.0

_lock = threading.Lock()


def _mel_filterbank(n_fft, n_mels, sr, fmin=80.0, fmax=7600.0):
    freqs = np.linspace(fmin, min(fmax, sr / 2 - 100), n_mels + 2)
    bins = np.floor((n_fft + 1) * freqs / sr).astype(int)
    fb = np.zeros((n_mels, n_fft // 2 + 1), dtype=np.float32)
    for i in range(n_mels):
        left, center, right = bins[i], bins[i + 1], bins[i + 2]
        if center <= left:
            center = left + 1
        if right <= center:
            right = center + 1
        for k in range(left, min(center, fb.shape[1])):
            fb[i, k] = (k - left) / (center - left)
        for k in range(center, min(right, fb.shape[1])):
            fb[i, k] = (right - k) / (right - center)
    return fb


def _frames(x, sr, frame_seconds=0.025, hop_seconds=0.01):
    frame = int(frame_seconds * sr)
    hop = int(hop_seconds * sr)
    n = 1 + (len(x) - frame) // hop
    if n < 5:
        return None
    idx = np.arange(frame)[None, :] + hop * np.arange(n)[:, None]
    fr = x[idx] * np.hamming(frame)
    return fr, frame, hop


def _pitch(fr, sr, frame):
    fr = fr - fr.mean(axis=1, keepdims=True)
    rms = np.sqrt((fr ** 2).mean(axis=1))
    gate = max(np.median(rms) * 0.8, 0.005)
    sel = fr[rms > gate]
    if len(sel) < 3:
        return 0.0, 0.0, 0.0
    lo, hi = int(sr / 400), min(int(sr / 80), frame)
    ac = np.array([np.correlate(f, f, "full")[frame - 1:frame + hi] for f in sel])
    lags = np.arange(lo, hi)
    norm = ac[:, 0:1] + 1e-9
    rel = ac[:, lags] / norm
    best = lags[np.argmax(rel, axis=1)]
    strength = rel.max(axis=1)
    ok = strength > 0.35
    if ok.sum() < 3:
        return 0.0, 0.0, 0.0
    f0 = sr / best[ok]
    return float(np.median(f0)), float(f0.std()), float(ok.mean())


def embed(audio, sr=None, n_mels=40):
    x = np.asarray(audio, dtype=np.float32)
    if x.ndim > 1:
        x = x[:, 0]
    if x.dtype.kind in "iu" or float(np.max(np.abs(x))) > 1.5:
        x = x / 32768.0
    if sr is None:
        sr = 16000
    sr = int(sr)
    if sr != 16000 and len(x) > int(sr * 0.2):
        n = int(len(x) * 16000 / sr)
        x = np.interp(np.linspace(0, len(x) - 1, n), np.arange(len(x)), x).astype(np.float32)
        sr = 16000
    packed = _frames(x, sr)
    if packed is None:
        return None
    fr, frame, hop = packed

    spec = np.abs(np.fft.rfft(fr, n=512, axis=1)) ** 2
    rms = np.sqrt(spec.sum(axis=1) / 512)
    floor = np.median(rms)
    voiced = rms > max(floor * 2.0, 1e-4)
    if voiced.sum() >= 5:
        spec = spec[voiced]
        fr_v = fr[voiced]
    else:
        fr_v = fr
    mel = spec @ _mel_filterbank(512, n_mels, sr).T
    v = np.mean(np.log(mel + 1e-10), axis=0)
    v = v - v.mean()
    n = np.linalg.norm(v)
    if n < 1e-8:
        return None
    v = (v / n).astype(np.float32)

    f0, f0_std, voiced_frac = _pitch(fr, sr, frame)
    if voiced_frac < 0.1:
        f0, f0_std = 0.0, 0.0
    return {"spec": v, "f0": f0, "f0_std": f0_std}


def spectral_cosine(a, b):
    if a is None or b is None:
        return 0.0
    va, vb = a["spec"], b["spec"]
    return float(np.dot(va, vb) / (np.linalg.norm(va) * np.linalg.norm(vb) + 1e-9))


def pitch_similarity(a, b):
    if a is None or b is None:
        return 0.0
    if a["f0"] <= 0 or b["f0"] <= 0:
        return 0.5
    d = abs(a["f0"] - b["f0"])
    ds = abs(a["f0_std"] - b["f0_std"])
    return float(np.exp(-(d ** 2) / (2 * PITCH_SIGMA ** 2)) * np.exp(-(ds ** 2) / (2 * PITCH_STD_SIGMA ** 2)))


def similarity(a, b):
    sim = 0.5 * spectral_cosine(a, b) + 0.5 * pitch_similarity(a, b)
    return float(min(max(sim, 0.0), 1.0))


def load_db():
    if not DB.exists():
        return [], np.zeros((0, 40), dtype=np.float32), np.zeros((0, 2), dtype=np.float32)
    try:
        data = np.load(DB, allow_pickle=True)
        return (
            list(data["names"]),
            data["specs"],
            data["f0s"],
        )
    except Exception:
        return [], np.zeros((0, 40), dtype=np.float32), np.zeros((0, 2), dtype=np.float32)


def save_db(names, specs, f0s):
    DB.parent.mkdir(exist_ok=True)
    np.savez(
        DB,
        names=np.array(names, dtype=object),
        specs=np.asarray(specs, dtype=np.float32),
        f0s=np.asarray(f0s, dtype=np.float32),
    )


def enroll(name, audio, sr=None):
    v = embed(audio, sr)
    if v is None:
        return False
    with _lock:
        names, specs, f0s = load_db()
        rows = [i for i, n in enumerate(names) if n == name]
        if rows:
            i = rows[0]
            specs[i] = (specs[i] + v["spec"]) / max(np.linalg.norm(specs[i] + v["spec"]), 1e-9)
            f0s[i] = (f0s[i] + np.array([v["f0"], v["f0_std"]])) / 2.0
        else:
            names.append(name)
            specs = np.vstack([specs, v["spec"][None, :]])
            f0s = np.vstack([f0s, np.array([[v["f0"], v["f0_std"]]])])
        save_db(names, specs, f0s)
    return True


def identify(audio, sr=None):
    v = embed(audio, sr)
    if v is None:
        return None, None
    with _lock:
        names, specs, f0s = load_db()
    if not names:
        return None, None
    sims = []
    for i, name in enumerate(names):
        other = {"spec": specs[i], "f0": f0s[i][0], "f0_std": f0s[i][1]}
        sims.append(similarity(v, other))
    sims = np.array(sims)
    best = int(np.argmax(sims))
    if sims[best] >= SIMILAR:
        return str(names[best]), float(sims[best])
    return None, float(sims[best])


def forget_all():
    with _lock:
        if DB.exists():
            DB.unlink()
