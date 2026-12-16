"""Max repair tool: double-click fix_max.bat to run me.

Forces this folder to match the latest version on GitHub (throwing away any
stale files), clears old caches, then tests voice and microphone with a
plain-English report."""
import shutil
import subprocess
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT))

LINE = "-" * 60


def run(cmd):
    try:
        r = subprocess.run(cmd, cwd=str(ROOT), capture_output=True, text=True, timeout=180)
        return r.returncode, (r.stdout or "") + (r.stderr or "")
    except Exception as e:
        return 1, f"{e.__class__.__name__}: {e}"


def section(title):
    print()
    print(LINE)
    print(title)
    print(LINE)


print("=" * 60)
print("  MAX REPAIR TOOL")
print("=" * 60)

section("STEP 1: Forcing this folder to match GitHub (latest version)")

if not (ROOT / ".git").exists():
    print("[X] This folder is NOT a GitHub copy - repairing from here is impossible.")
    print("    Open the folder where you once ran 'git clone' (it has a start_max.bat),")
    print("    and double-click fix_max.bat THERE.")
    try:
        input("Press Enter to close...")
    except EOFError:
        pass
    sys.exit(1)

code, out = run(["git", "fetch", "origin"])
if code != 0:
    print(f"[X] Could not reach GitHub: {out.strip()[:200]}")
    print("    Check your internet, then run me again.")
    try:
        input("Press Enter to close...")
    except EOFError:
        pass
    sys.exit(1)

code, out = run(["git", "reset", "--hard", "FETCH_HEAD"])
if code != 0:
    print(f"[X] Could not reset folder: {out.strip()[:200]}")
    try:
        input("Press Enter to close...")
    except EOFError:
        pass
    sys.exit(1)
print("[OK] Folder now matches the newest version on GitHub")

code, out = run(["git", "log", "-1", "--format=%h %s"])
print(f"[OK] Version: {out.strip()[:80]}")

section("STEP 2: Clearing old caches")

cleared = 0
for cache in ROOT.rglob("__pycache__"):
    try:
        shutil.rmtree(cache)
        cleared += 1
    except Exception:
        pass
print(f"[OK] Removed {cleared} old cache folder(s)")

section("STEP 3: Voice test")

cfg = ROOT / "config.yaml"
voice_name = "max-medium"
if cfg.exists():
    for line in cfg.read_text(encoding="utf-8", errors="ignore").splitlines():
        if "piper_voice" in line and ":" in line:
            voice_name = line.split(":", 1)[1].strip()
            break
print(f"[OK] Config says his voice is: {voice_name}")
if voice_name == "max-medium":
    print("[?] Voice is still the custom 'max-medium' - if it still sounds broken,")
    print("    tell me and I will re-forge it. Ryan (en_US-ryan-high) is the safe voice.")
try:
    import numpy as np
    from tts import PiperTTS

    tts = PiperTTS(voice_name)
    out_wav = ROOT / "voice_samples" / "voice_test.wav"
    out_wav.parent.mkdir(exist_ok=True)
    with wave.open(str(out_wav), "wb") as wav:
        tts.voice.synthesize_wav("Repair complete. I am Max, and my voice works now.", wav)
    with wave.open(str(out_wav), "rb") as wav:
        data = np.frombuffer(wav.readframes(wav.getnframes()), dtype=np.int16)
    secs = len(data) / wav.getframerate()
    print(f"[OK] He can speak: {secs:.1f} seconds of audio created")
    print(f"     Listen: double-click voice_samples\\voice_test.wav")
except Exception as e:
    print(f"[X] Voice engine failed: {e.__class__.__name__}: {e}")
    print("    Try: pip install -r requirements.txt")

section("STEP 4: Microphone test (why he may not answer you)")

print("I will record 3 seconds. Please say 'hey max' out loud now.")
try:
    import sounddevice as sd
    import numpy as np

    sr = 16000
    print("...recording...")
    rec = sd.rec(int(3 * sr), samplerate=sr, channels=1, dtype="int16")
    sd.wait()
    loud = float(np.sqrt(np.mean(rec.astype(np.float64) ** 2)))
    rec_path = ROOT / "voice_samples" / "mic_test.wav"
    rec_path.parent.mkdir(exist_ok=True)
    with wave.open(str(rec_path), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(sr)
        wav.writeframes(rec.tobytes())
    if loud < 30:
        print(f"[X] Your microphone heard almost NOTHING (loudness {loud:.0f}).")
        print("    THAT is why Max doesn't answer. Fix: Windows Settings > Sound")
        print("    > Input > pick your mic, speak, watch the bar move. Then run me again.")
    else:
        print(f"[OK] Your microphone works (loudness {loud:.0f})")
        print("     Playing your recording back - you should hear yourself:")
        try:
            sd.play(rec, sr)
            sd.wait()
            print("[OK] Playback done. If you heard yourself, mic + speakers are fine.")
        except Exception as e:
            print(f"[?] Could not play back: {e.__class__.__name__} (speakers may be busy)")
except Exception as e:
    print(f"[?] Could not test microphone: {e.__class__.__name__}: {e}")
    print("    (Max needs microphone permission: Settings > Privacy > Microphone)")

section("STEP 5: Speech understanding (does he recognize words?)")

try:
    saved = sys.modules.get("faster_whisper")
    sys.modules.pop("faster_whisper", None)
    import importlib
    fw = importlib.import_module("faster_whisper")
    if saved is not None:
        sys.modules["faster_whisper"] = saved
    import numpy as np

    model = fw.WhisperModel("tiny", device="cpu", compute_type="int8")
    mic_file = ROOT / "voice_samples" / "mic_test.wav"
    if mic_file.exists():
        with wave.open(str(mic_file), "rb") as wav:
            sr = wav.getframerate()
            audio = np.frombuffer(wav.readframes(wav.getnframes()), dtype=np.int16)
        segments, _ = model.transcribe(audio.astype(np.float32) / 32768.0, language="en")
        heard = " ".join(s.text for s in segments).strip()
        if heard:
            print(f'[OK] Your computer understood: "{heard[:100]}"')
        else:
            print("[X] Speech recognition heard nothing in your recording.")
            print("    If STEP 4 said the mic works, the words may have been too quiet.")
    else:
        print("[?] No microphone recording to check (STEP 4 was skipped or failed).")
except Exception as e:
    print(f"[?] Speech recognition not ready: {e.__class__.__name__}")
    print("    Fix: pip install faster-whisper")
    print("    (Without it Max cannot understand your speech at all!)")

print()
print("=" * 60)
print("  DONE. Now start Max with start_max.bat and say: Hey Max")
print("  If he still fails, send me EVERYTHING this window printed.")
print("=" * 60)
try:
    input("Press Enter to close...")
except EOFError:
    pass
