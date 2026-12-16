import re
import sys
from pathlib import Path

import yaml

from tts import PiperTTS

VOICES = [
    "max-medium",
    "en_US-ryan-high",
    "en_US-amy-medium",
    "en_US-lessac-medium",
    "en_GB-alba-medium",
    "en_US-arlssa-medium",
]


def main():
    print("Pick a voice for Max. You will hear a sample of each.\n")
    for i, name in enumerate(VOICES, 1):
        label = " <- Max's own voice (created for him)" if name == "max-medium" else ""
        print(f"  {i}. {name}{label}")
    choice = input("\nType a number (or Enter for 1): ").strip() or "1"
    voice = VOICES[int(choice) - 1]

    print(f"\nDownloading {voice} (one time, ~60MB)...")
    tts = PiperTTS(voice)
    print("Playing sample: 'Hey, it's Max. I'm going to take good care of you.'")
    tts.speak("Hey, it's Max. I'm going to take good care of you.")

    sure = input("\nUse this voice? [Y/n] ").strip().lower()
    if sure in ("", "y", "yes"):
        path = Path(__file__).resolve().parent / "config.yaml"
        cfg = yaml.safe_load(path.read_text(encoding="utf-8")) or {}
        cfg.setdefault("tts", {})
        cfg["tts"]["backend"] = "piper"
        cfg["tts"]["piper_voice"] = voice
        path.write_text(yaml.safe_dump(cfg, sort_keys=False), encoding="utf-8")
        print(f"Saved. Max now speaks with {voice}. Restart Max to apply.")
    else:
        print("Kept the old voice. Run this again anytime.")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit(1)
