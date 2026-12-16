import re

import numpy as np


class ListenWakeWord:
    """Always-on wake engine: listens for the spoken phrase (e.g. 'hey max')
    with a small local speech model, energy-gated so silence costs nothing."""

    def __init__(self, cfg, transcriber=None):
        ww = cfg.get("wake_word", {})
        audio = cfg.get("audio", {})
        self.phrases = [
            p.strip().lower()
            for p in ww.get("phrase", "hey max").split("|")
            if p.strip()
        ]
        self.energy = audio.get("energy_threshold", 300)
        self.model = transcriber or self._load_model(ww.get("listen_model", "tiny"))
        self.check_every = int(ww.get("check_every_frames", 3))
        self.window_limit = int(ww.get("window_frames", 6))
        self.window = []
        self.speech_seen = False

    def _load_model(self, name):
        from faster_whisper import WhisperModel

        return WhisperModel(name, device="cpu", compute_type="int8")

    def _hits(self, text):
        t = " ".join(text.lower().split())
        if any(p in t for p in self.phrases):
            return True
        return bool(re.search(r"\bmax\b", t))

    def wait(self, mic):
        self.window.clear()
        self.speech_seen = False
        count = 0
        for frame in mic.frames():
            rms = float(np.sqrt(np.mean(frame.astype(np.float32) ** 2)))
            if rms > self.energy:
                self.speech_seen = True
            self.window.append(frame)
            if len(self.window) > self.window_limit:
                self.window.pop(0)
            count += 1
            if self.speech_seen and count >= self.check_every:
                count = 0
                audio = np.concatenate(self.window).astype(np.float32) / 32768.0
                segments, _ = self.model.transcribe(
                    audio, language="en", beam_size=1, without_timestamps=True
                )
                text = " ".join(s.text for s in segments).strip()
                if text and self._hits(text):
                    self.window.clear()
                    self.speech_seen = False
                    return
