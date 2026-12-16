import os
import queue as _queue
import tempfile
import threading
import time as _time
import wave
from pathlib import Path

import numpy as np
import requests

ROOT = Path(__file__).resolve().parent
VOICES_DIR = ROOT / "models" / "piper"


def _play_wav(path, mic_queue=None, checker=None):
    import sounddevice as sd

    with wave.open(str(path), "rb") as wav:
        rate = wav.getframerate()
        data = np.frombuffer(wav.readframes(wav.getnframes()), dtype=np.int16)

    sd.play(data, rate)
    if not mic_queue or not checker:
        sd.wait()
        return False

    buf = []
    interrupted = False
    while sd.is_playing():
        try:
            while True:
                buf.append(mic_queue.get_nowait())
        except _queue.Empty:
            pass
        if len(buf) >= 2:
            audio = np.concatenate(buf).astype(np.float32) / 32768.0
            try:
                hit = checker(audio)
            except Exception:
                hit = False
            if hit:
                sd.stop()
                interrupted = True
                break
            buf = buf[-1:]
        _time.sleep(0.05)
    if not interrupted:
        while sd.is_playing():
            _time.sleep(0.05)
    return interrupted


class PiperTTS:
    BASE = "https://huggingface.co/rhasspy/piper-voices/resolve/main"

    def __init__(self, voice_name="max-medium"):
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
        self.mic_queue = None
        self.interrupt_checker = None

    def speak(self, text, length_scale=None):
        with self.lock:
            path = Path(tempfile.gettempdir()) / "max_tts.wav"
            with wave.open(str(path), "wb") as wav:
                if length_scale and abs(length_scale - 1.0) > 0.01:
                    from piper import SynthesisConfig

                    config = SynthesisConfig(length_scale=float(length_scale))
                    self.voice.synthesize_wav(text, wav, syn_config=config)
                else:
                    self.voice.synthesize_wav(text, wav)
            return _play_wav(path, self.mic_queue, self.interrupt_checker)


class XttsTTS:
    def __init__(self, speaker_wav):
        os.environ.setdefault("COQUI_TOS_AGREED", "1")
        from TTS.api import TTS

        self.tts = TTS("tts_models/multilingual/multi-dataset/xtts_v2")
        self.speaker_wav = str(ROOT / speaker_wav)
        self.lock = threading.Lock()
        self.mic_queue = None
        self.interrupt_checker = None

    def speak(self, text, length_scale=None):
        with self.lock:
            path = Path(tempfile.gettempdir()) / "max_tts.wav"
            self.tts.tts_to_file(
                text=text,
                speaker_wav=self.speaker_wav,
                language="en",
                file_path=str(path),
            )
            return _play_wav(path, self.mic_queue, self.interrupt_checker)


def make_tts(cfg):
    backend = cfg["tts"].get("backend", "piper")
    if backend == "xtts":
        return XttsTTS(cfg["tts"].get("xtts_speaker_wav", "voice/sample.wav"))
    return PiperTTS(cfg["tts"].get("piper_voice", "max-medium"))
