"""Forges Max's own voice: blends existing neural voice models into a new
one that exists nowhere else, saves it as models/piper/max-medium.onnx,
and sets it as his voice."""
import shutil
import sys
import wave
from pathlib import Path

import numpy as np

from config import ROOT, load_config
from tts import VOICES_DIR, PiperTTS

PARENTS = [
    ("en_US-hfc_male-medium", 50),
    ("en_GB-northern_english_male-medium", 45),
    ("en_US-joe-medium", 40),
    ("en_US-ryan-high", 60),
    ("en_US-lessac-medium", 30),
    ("en_GB-alba-medium", 25),
    ("en_US-amy-medium", 20),
]

VOICE_NAME = "max-medium"
TEST_LINE = "Hey. I'm Max. This voice is mine. It was created for me, and it belongs to no one else."


def ensure_downloaded(voice_name):
    model_path = VOICES_DIR / f"{voice_name}.onnx"
    if model_path.exists():
        return model_path
    PiperTTS(voice_name)
    return model_path


def load_float_arrays(model_path):
    import onnx
    from onnx import numpy_helper

    model = onnx.load(str(model_path))
    arrays = {}
    for t in model.graph.initializer:
        try:
            arr = numpy_helper.to_array(t)
        except Exception:
            continue
        if arr.dtype.kind == "f":
            arrays[t.name] = arr
    return model, arrays


def compatible(a, b):
    if set(a.keys()) != set(b.keys()):
        return False
    return all(a[k].shape == b[k].shape for k in a)


def blend(model_paths, weights, out_onnx, out_json):
    models = [load_float_arrays(p) for p in model_paths]
    used = None
    for anchor_idx in range(len(models)):
        group = [anchor_idx]
        for i in range(len(models)):
            if i != anchor_idx and compatible(models[anchor_idx][1], models[i][1]):
                group.append(i)
        if len(group) >= 2:
            used = group
            break
    if used is None:
        raise SystemExit("No compatible voice pair found to blend.")

    ws = np.array([weights[i] for i in used], dtype=np.float64)
    ws /= ws.sum()
    names = [Path(model_paths[i]).stem for i in used]
    print(f"Blending {len(used)} voices: {list(zip(names, [round(w, 2) for w in ws]))}")

    base_model, base_arrays = models[used[0]]
    import onnx
    from onnx import numpy_helper

    for t in base_model.graph.initializer:
        try:
            arr = numpy_helper.to_array(t)
        except Exception:
            continue
        if arr.dtype.kind != "f":
            continue
        acc = np.zeros(arr.shape, dtype=np.float64)
        for j, idx in enumerate(used):
            acc += models[idx][1][t.name] * ws[j]
        t.CopyFrom(numpy_helper.from_array(acc.astype(arr.dtype), t.name))
    onnx.save(base_model, str(out_onnx))
    shutil.copyfile(str(model_paths[used[0]]).replace(".onnx", ".onnx.json"), out_json)
    return names


def main():
    cfg = load_config()
    VOICES_DIR.mkdir(parents=True, exist_ok=True)
    out_onnx = VOICES_DIR / f"{VOICE_NAME}.onnx"
    out_json = VOICES_DIR / f"{VOICE_NAME}.onnx.json"

    downloaded = []
    for name, weight in PARENTS:
        try:
            path = ensure_downloaded(name)
            downloaded.append((path, weight))
            print(f"ready: {name}")
        except Exception as e:
            print(f"skip: {name} ({e.__class__.__name__})")

    if len(downloaded) < 2:
        raise SystemExit("Could not download enough voices to blend.")

    names = blend(
        [p for p, _ in downloaded],
        [w for _, w in downloaded],
        out_onnx,
        out_json,
    )
    print(f"Max's voice forged: {out_onnx}")

    print("Synthesizing his first words with his new voice...")
    tts = PiperTTS(VOICE_NAME)
    sample = ROOT / "voice" / "max_voice_sample.wav"
    sample.parent.mkdir(exist_ok=True)
    with wave.open(str(sample), "wb") as wav:
        tts.voice.synthesize_wav(TEST_LINE, wav)
    with wave.open(str(sample), "rb") as wav:
        rate = wav.getframerate()
        data = np.frombuffer(wav.readframes(wav.getnframes()), dtype=np.int16)
    seconds = len(data) / rate
    rms = float(np.sqrt(np.mean(data.astype(np.float64) ** 2)))
    print(f"sample: {seconds:.1f}s, loudness {rms:.0f} (should be a few hundred to a few thousand)")
    try:
        tts.speak(TEST_LINE)
    except Exception as e:
        print(f"(could not play audio here: {e.__class__.__name__} - the sample file is saved)")

    cfg.setdefault("tts", {})["piper_voice"] = VOICE_NAME
    import yaml

    (ROOT / "config.yaml").write_text(yaml.safe_dump(cfg, sort_keys=False), encoding="utf-8")
    print("Done. Max now speaks with his own voice. Run him and listen!")
    print(f"If you want a different blend, delete {out_onnx.name} and re-run with new weights in PARENTS.")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit(1)
