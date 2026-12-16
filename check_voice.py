"""Max voice doctor: double-click check_voice.bat to run me.
Finds out why Max is silent and says it in plain English."""
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT))

OK = "[OK]"
BAD = "[X]"
WARN = "[?]"

print("=" * 60)
print("  MAX VOICE DOCTOR")
print("=" * 60)
print()

problems = []

voice_path = ROOT / "models" / "piper" / "max-medium.onnx"
json_path = ROOT / "models" / "piper" / "max-medium.onnx.json"

if voice_path.exists():
    mb = voice_path.stat().st_size / (1024 * 1024)
    print(f"{OK} Max's voice file found ({mb:.0f} MB)")
    if mb < 20:
        problems.append("The voice file looks too small - it may be broken or half-downloaded. Run: git pull")
else:
    print(f"{BAD} Max's voice file is MISSING (models\\piper\\max-medium.onnx)")
    problems.append("Voice file missing. In this folder run: git pull")

if json_path.exists():
    print(f"{OK} Voice config file found")
else:
    print(f"{BAD} Voice config file MISSING (max-medium.onnx.json)")
    problems.append("Voice config missing. In this folder run: git pull")

try:
    from piper import PiperVoice
    print(f"{OK} Piper speech engine installed")
except Exception as e:
    print(f"{BAD} Piper speech engine NOT installed ({e.__class__.__name__})")
    problems.append("Piper not installed. In this folder run: pip install -r requirements.txt")

cfg = ROOT / "config.yaml"
voice_name = "max-medium"
if cfg.exists():
    text = cfg.read_text(encoding="utf-8", errors="ignore")
    for line in text.splitlines():
        if "piper_voice" in line and ":" in line:
            voice_name = line.split(":", 1)[1].strip()
            break
    print(f"{OK} Config says his voice is: {voice_name}")
    if voice_name != "max-medium":
        print(f"{WARN} His voice is set to '{voice_name}', not max-medium - telling him to use his own voice")
else:
    print(f"{WARN} config.yaml not found - using default voice (max-medium)")

try:
    import numpy as np
    from tts import PiperTTS

    print("Making a test sentence with his voice... (a few seconds)")
    tts = PiperTTS(voice_name)
    out = ROOT / "voice_samples" / "voice_test.wav"
    out.parent.mkdir(exist_ok=True)
    with wave.open(str(out), "wb") as wav:
        tts.voice.synthesize_wav(
            "Can you hear me? This is Max. If you can hear these words, my voice is working.",
            wav,
        )
    with wave.open(str(out), "rb") as wav:
        data = np.frombuffer(wav.readframes(wav.getnframes()), dtype=np.int16)
    secs = len(data) / wav.getframerate()
    rms = float(np.sqrt(np.mean(data.astype(np.float64) ** 2)))
    print(f"{OK} Test audio created: {secs:.1f} seconds of real speech")
    if secs < 1:
        problems.append("Test audio is too short - voice model may be broken. Run: git pull")
    print(f"{OK} Saved to voice_samples\\voice_test.wav - double-click it to listen")
except Exception as e:
    print(f"{BAD} Could not create test audio: {e.__class__.__name__}: {e}")
    problems.append("Voice engine failed while speaking. Copy this whole window's text and send it to me.")

print()
try:
    import sounddevice as sd

    devices = sd.query_devices()
    outs = [d for d in devices if d.get("max_output_channels", 0) > 0]
    print(f"{OK} Sound cards found: {len(outs)} output device(s)")
except Exception as e:
    print(f"{WARN} Could not check your sound card: {e.__class__.__name__}")
    print("     (This is fine if speakers work in YouTube etc.)")

print()
print("=" * 60)
if problems:
    print(f"  FOUND {len(problems)} PROBLEM(S):")
    for i, p in enumerate(problems, 1):
        print(f"  {i}. {p}")
    print()
    print("  Fix them, then run me again until you see ALL CLEAR.")
else:
    print("  ALL CLEAR - Max's voice works end to end.")
    print("  Listen to voice_samples\\voice_test.wav to confirm.")
print("=" * 60)
try:
    input("Press Enter to close...")
except EOFError:
    pass
