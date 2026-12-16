from config import load_config

cfg = load_config()

print("Step 1 of 3: downloading the speech-to-text model (runs once, ~500MB)...")
from faster_whisper import WhisperModel

WhisperModel(
    cfg["stt"].get("model", "small"),
    device="cpu",
    compute_type=cfg["stt"].get("compute_type", "int8"),
)

print("Step 2 of 3: downloading the wake word model...")
if cfg["wake_word"].get("engine", "listen") == "listen":
    from faster_whisper import WhisperModel

    WhisperModel(cfg["wake_word"].get("listen_model", "tiny"), device="cpu", compute_type="int8")
else:
    from openwakeword.utils import download_models

    download_models()

print("Step 3 of 3: downloading the Piper voice...")
from tts import PiperTTS

PiperTTS(cfg["tts"]["piper_voice"])

print("All models ready.")
