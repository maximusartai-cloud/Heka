import os
import sys
import wave
from datetime import datetime
from pathlib import Path

import numpy as np
import sounddevice as sd
import yaml

ROOT = Path(__file__).resolve().parent
SAMPLE_SECONDS = 15
SAMPLE_RATE = 22050


def update_config(speaker_wav):
    path = ROOT / "config.yaml"
    cfg = yaml.safe_load(path.read_text(encoding="utf-8")) or {}
    cfg.setdefault("tts", {})
    cfg["tts"]["backend"] = "xtts"
    cfg["tts"]["xtts_speaker_wav"] = speaker_wav
    path.write_text(yaml.safe_dump(cfg, sort_keys=False), encoding="utf-8")


def main():
    args = sys.argv[1:]
    voice_dir = ROOT / "voice"
    voice_dir.mkdir(exist_ok=True)

    if args:
        src = Path(args[0])
        if not src.exists():
            print(f"File not found: {src}")
            sys.exit(1)
        out = voice_dir / "sample.wav"
        out.write_bytes(src.read_bytes())
        print(f"Using provided sample: {out}")
    else:
        print(f"Record {SAMPLE_SECONDS} seconds of the voice you want Max to use.")
        print("Speak naturally: a few sentences, pauses included. Starting in 3...")
        for i in (3, 2, 1):
            print(i)
            sd.sleep(1000)
        print("RECORDING - talk now!")
        recording = sd.rec(
            SAMPLE_SECONDS * SAMPLE_RATE,
            samplerate=SAMPLE_RATE,
            channels=1,
            dtype="int16",
        )
        sd.wait()
        out = voice_dir / "sample.wav"
        with wave.open(str(out), "wb") as wav:
            wav.setnchannels(1)
            wav.setsampwidth(2)
            wav.setframerate(SAMPLE_RATE)
            wav.writeframes(recording.tobytes())
        print(f"Saved sample: {out}")

    print("\nDownloading the voice-cloning model (one time, ~2GB, be patient)...")
    os.environ.setdefault("COQUI_TOS_AGREED", "1")
    from TTS.api import TTS

    tts = TTS("tts_models/multilingual/multi-dataset/xtts_v2")

    test = voice_dir / "max_test.wav"
    print("Generating a test line with the cloned voice (slow on CPU, ~1 minute)...")
    tts.tts_to_file(
        text="Hey, it's Max. This is my new voice, cloned from your sample. "
        "I'll take good care of you.",
        speaker_wav=str(out),
        language="en",
        file_path=str(test),
    )
    print(f"Test audio written to: {test}")

    update_config(os.path.relpath(out, ROOT).replace("\\", "/"))
    print("\nDone. Max is now set to the cloned voice (backend: xtts in config.yaml).")
    print("Note: this voice uses ~3GB RAM while talking and is slower than Piper.")
    print("To switch back to the fast built-in voice, set backend: piper in config.yaml.")


if __name__ == "__main__":
    main()
