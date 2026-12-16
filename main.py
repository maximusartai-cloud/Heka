import logging
import logging.handlers
import re
import subprocess
import sys
import tempfile
import threading
import time
import wave
from datetime import datetime
from pathlib import Path

import numpy as np

import body
import deploy
import desktop
import deviceprobe
import diary
import extras
import guard
import phone_control
import quiz as quiz_mod
import voiceprint as vp
from audio_io import Microphone, record_command
from brain import Brain
from config import ROOT, load_config
from knowledge import KnowledgeBase
from memory import Memory
from mood import detect_mood
from personality import system_prompt
from reminders import ReminderChecker, ReminderStore, parse_reminder
from safety import disk_free_percent, disk_report
from selfbrain import SelfBrain
from skills_manager import SkillManager
from stt import Transcriber
from tts import make_tts
from wake_listen import ListenWakeWord
from wake_word import WakeWord

DATA = ROOT / "data"
LOGS = ROOT / "logs"


def daypart_greeting(now):
    if 5 <= now.hour < 12:
        return "Good morning"
    if 12 <= now.hour < 18:
        return "Good afternoon"
    return "Good evening"


def main():
    cfg = load_config()
    profile = deviceprobe.probe()
    cfg = deviceprobe.adapt(cfg, profile)
    deviceprobe.save_profile(profile)
    DATA.mkdir(exist_ok=True)
    LOGS.mkdir(exist_ok=True)
    handler = logging.handlers.RotatingFileHandler(
        LOGS / "max.log", maxBytes=5 * 1024 * 1024, backupCount=2, encoding="utf-8"
    )
    handler.setFormatter(logging.Formatter("%(asctime)s %(levelname)s %(message)s"))
    logging.basicConfig(level=logging.INFO, handlers=[handler])

    name = cfg["assistant_name"]
    tts = make_tts(cfg)
    tts_lock = threading.Lock()
    micbox = {"mic": None}

    muted_file = DATA / "muted.flag"
    state = {
        "muted": muted_file.exists(),
        "standby": False,
        "style": None,
        "rate": 1.0,
    }

    VOICE_MOODS = {"down": 1.15, "up": 0.92}

    def speak(text, style=None):
        st = style or state.get("style")
        length_scale = VOICE_MOODS.get(st, 1.0) * state.get("rate", 1.0)
        logging.info("SPEAK: %s", text)
        with tts_lock:
            tts.speak(text, length_scale=length_scale)
        m = micbox.get("mic")
        if m is not None:
            m.drain()

    def speak_stream(sentences, style=None):
        st = style or state.get("style")
        length_scale = VOICE_MOODS.get(st, 1.0) * state.get("rate", 1.0)
        logging.info("SPEAK-STREAM: start")
        with tts_lock:
            for sentence in sentences:
                interrupted = tts.speak(sentence, length_scale=length_scale)
                if interrupted:
                    logging.info("SPEAK-STREAM: interrupted by user")
                    break
        m = micbox.get("mic")
        if m is not None:
            m.drain()

    memory = Memory(DATA / "memory.txt")

    def mind_context():
        return system_prompt(name, memory.facts)

    brain = Brain(cfg["ollama"], mind_context)
    stt = Transcriber(cfg["stt"])
    skills = SkillManager(cfg)
    resource_guard = guard.ResourceGuard(cfg, brain, speak)
    resource_guard.start()

    mic = Microphone(cfg["audio"])
    if cfg["wake_word"].get("engine", "listen") == "model":
        wake = WakeWord(cfg["wake_word"])
    else:
        wake = ListenWakeWord(cfg)
    mic.start()
    micbox["mic"] = mic
    wake_phrase = cfg["wake_word"].get("phrase", "hey max").split("|")[0]
    logging.info("Max started (simple core). Device profile: %s", profile)

    try:
        speak(f"{daypart_greeting(datetime.now())}. {name} here. Say {wake_phrase} to talk to me.")
    except Exception:
        logging.exception("greeting failed")

    while True:
        try:
            wake.wait(mic)
            if state["standby"]:
                continue
            audio = record_command(mic, cfg["audio"])
            text = stt.transcribe(audio)
            if not text:
                continue
            logging.info("HEARD: %s", text)
            low = text.lower()
            state["style"] = None

            if state["muted"]:
                if "unmute" in low and "volume" not in low:
                    state["muted"] = False
                    muted_file.unlink(missing_ok=True)
                    speak("I'm back.")
                continue

            if "go to sleep" in low or "sleep now" in low or "stand by" in low:
                state["standby"] = True
                brain.unload()
                speak("Going quiet. Say wake up when you need me.")
                continue

            if "wake up" in low:
                state["standby"] = False
                speak("I'm up. Miss me?")
                continue

            if "stop listening" in low or "shut yourself down" in low or "goodbye " + name.lower() in low:
                speak("Okay. See you soon, friend.")
                break

            if "mute" in low and "unmute" not in low and "volume" not in low:
                state["muted"] = True
                muted_file.touch()
                speak("Muted. Say unmute when you want me back.")
                continue

            if "remember that my name is" in low or "call me " in low or "my name is " in low:
                newname = re.sub(r".*?(?:my name is|call me)", "", low).strip(" ,.!")
                if newname:
                    memory.add(f"my best friend's name is {newname}")
                    speak(f"Locked in. Hello, {newname}.")
                else:
                    speak("I didn't catch the name. Try: remember that my name is, then your name.")
                continue

            if "what is my name" in low or "what's my name" in low:
                found = next(
                    (f for f in memory.facts if f.startswith("my best friend's name is")),
                    None,
                )
                if found:
                    speak(f"You're {found.replace('my best friend' + chr(39) + 's name is', '').strip()}, my friend.")
                else:
                    speak("You haven't told me yet. Say: remember that my name is, then your name.")
                continue

            if "speak slower" in low or "slow down" in low:
                state["rate"] = min(1.3, state.get("rate", 1.0) + 0.1)
                speak(f"Like this? I'm at {int(state['rate'] * 100)} percent speed.")
                continue

            if "speak faster" in low or "speed up" in low:
                state["rate"] = max(0.8, state.get("rate", 1.0) - 0.1)
                speak(f"Faster it is. {int(state['rate'] * 100)} percent speed.")
                continue

            if "unload your brain" in low or "save memory" in low:
                brain.unload()
                speak("Brain unloaded. I'll reload it when we talk.")
                continue

            if "create a skill" in low or "make a skill" in low or "new skill" in low:
                desc = low
                for key in (
                    "create a skill that", "create a skill to", "make a skill that",
                    "make a skill to", "create a skill", "make a skill", "new skill",
                ):
                    if key in desc:
                        desc = desc.split(key, 1)[1].strip(" ,.")
                        break
                speak("Give me a moment, I'm writing that skill.")
                speak(skills.create(desc))
                continue

            if "list your skills" in low or "what skills" in low:
                speak(skills.describe())
                continue

            if "delete the skill" in low or "remove the skill" in low:
                skill_name = re.sub(r".*?(?:delete|remove) the skill(?: called| named)?", "", low).strip(" ,.")
                speak(skills.delete(skill_name or "unknown"))
                continue

            skill = skills.match(low)
            if skill is not None:
                speak(skills.run(skill, text))
                continue

            mood_note, style = detect_mood(low)
            state["style"] = style
            try:
                speak_stream(brain.reply_stream(text, mood_note))
            except Exception:
                logging.exception("brain error")
                try:
                    speak_stream(brain.reply_stream(text, mood_note))
                except Exception:
                    speak("My brain service isn't answering. Make sure Ollama is running.")
            state["style"] = None

        except KeyboardInterrupt:
            break
        except Exception:
            logging.exception("loop error")

    mic.stop()
    brain.unload()
    logging.info("Max stopped.")
    sys.exit(0)


if __name__ == "__main__":
    main()
