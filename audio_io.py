import queue

import numpy as np
import sounddevice as sd


class Microphone:
    def __init__(self, audio_cfg):
        self.rate = int(audio_cfg.get("sample_rate", 16000))
        self.block = int(self.rate * audio_cfg.get("block_seconds", 0.8))
        self.q = queue.Queue()
        self.stream = None

    def start(self):
        self.stream = sd.InputStream(
            samplerate=self.rate,
            channels=1,
            dtype="int16",
            blocksize=self.block,
            callback=self._callback,
        )
        self.stream.start()

    def stop(self):
        if self.stream is not None:
            self.stream.stop()
            self.stream.close()
            self.stream = None

    def _callback(self, indata, frames, time_info, status):
        self.q.put(indata[:, 0].copy())

    def frames(self):
        while True:
            yield self.q.get()

    def drain(self):
        dropped = 0
        while True:
            try:
                self.q.get_nowait()
                dropped += 1
            except queue.Empty:
                return dropped


def record_command(mic, audio_cfg):
    frames = []
    heard_speech = False
    quiet = 0.0
    total = 0
    rate = mic.rate
    threshold = audio_cfg.get("energy_threshold", 300)
    silence_limit = audio_cfg.get("silence_seconds", 1.0)
    max_seconds = audio_cfg.get("max_command_seconds", 12)
    no_speech_seconds = audio_cfg.get("no_speech_seconds", 4)
    block_seconds = mic.block / rate

    for frame in mic.frames():
        frames.append(frame)
        total += len(frame)
        rms = float(np.sqrt(np.mean(frame.astype(np.float32) ** 2)))
        if rms > threshold:
            heard_speech = True
            quiet = 0.0
        elif heard_speech:
            quiet += block_seconds
            if quiet >= silence_limit:
                break
        elif not heard_speech and total / rate >= no_speech_seconds:
            return np.zeros(0, dtype=np.float32)
        if total / rate >= max_seconds:
            break

    if not frames:
        return np.zeros(0, dtype=np.float32)
    audio = np.concatenate(frames).astype(np.float32) / 32768.0
    return audio
