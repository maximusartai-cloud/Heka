import os
import tempfile
import threading
import wave
from pathlib import Path

import numpy as np
import requests

ROOT = Path(__file__).resolve().parent
VOICES_DIR = ROOT / "models" / "piper"


def _play_wav(path):
    import sounddevice as sd

    with wave.open(str(path), "rb") as wav:
        rate = wav.getframerate()
        data = np.frombuffer(wav.readframes(wav.getnframes()), dtype=np.int16)
    sd.play(data, rate)
    sd.wait()


class PiperTTS:
    BASE = "https://huggingface.co/rhasspy/piper-voices/resolve/main"

    def __init__(self, voice_name="en_US-amy-medium"):
        model_path = VOICES_DIR / f"{voice_name}.onnx"
        if not model_path.exists():
            lang, name, quality = voice_name.split("-")
            VOICES_DIR.mkdir(parents=True, exist_ok=True)
            url = f"{self.BASE}/{lang[:2]}/{lang}/{name}/{quality}/{voice_name}.onnx"
            for suffix in ("", ".json"):
                r = requests.get(url + suffix, timeout=300)
                r.raise_for_status()
                (VOICES_DIR / f"{voice_name}.onnx{suffix}").write_bytes(r.content)
        from piper import PiperVoice

        self.voice = PiperVoice.load(str(model_path))
        self.lock = threading.Lock()

    def speak(self, text):
        with self.lock:
            path = Path(tempfile.gettempdir()) / "max_tts.wav"
            with wave.open(str(path), "wb") as wav:
                self.voice.synthesize_wav(text, wav)
            _play_wav(path)


class XttsTTS:
    def __init__(self, speaker_wav):
        os.environ.setdefault("COQUI_TOS_AGREED", "1")
        from TTS.api import TTS

        self.tts = TTS("tts_models/multilingual/multi-dataset/xtts_v2")
        self.speaker_wav = str(ROOT / speaker_wav)
        self.lock = threading.Lock()

    def speak(self, text):
        with self.lock:
            path = Path(tempfile.gettempdir()) / "max_tts.wav"
            self.tts.tts_to_file(
                text=text,
                speaker_wav=self.speaker_wav,
                language="en",
                file_path=str(path),
            )
            _play_wav(path)


def make_tts(cfg):
    backend = cfg["tts"].get("backend", "piper")
    if backend == "xtts":
        return XttsTTS(cfg["tts"].get("xtts_speaker_wav", "voice/sample.wav"))
    return PiperTTS(cfg["tts"].get("piper_voice", "en_US-amy-medium"))
