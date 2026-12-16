from faster_whisper import WhisperModel


class Transcriber:
    def __init__(self, cfg):
        self.model = WhisperModel(
            cfg.get("model", "small"),
            device="cpu",
            compute_type=cfg.get("compute_type", "int8"),
        )

    def transcribe(self, audio_float32):
        if audio_float32.size == 0:
            return ""
        segments, _ = self.model.transcribe(
            audio_float32, language="en", vad_filter=True, beam_size=1
        )
        return " ".join(s.text.strip() for s in segments).strip()
