import logging
import re
import sys
import threading
from datetime import datetime

from audio_io import Microphone, record_command
from brain import Brain
from config import ROOT, load_config
from knowledge import KnowledgeBase
from memory import Memory
from mood import detect_mood
from personality import system_prompt
from reminders import ReminderChecker, ReminderStore, parse_reminder
from safety import disk_report
from skills_manager import SkillManager
from stt import Transcriber
from tts import make_tts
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
    DATA.mkdir(exist_ok=True)
    LOGS.mkdir(exist_ok=True)
    logging.basicConfig(
        filename=str(LOGS / "max.log"),
        level=logging.INFO,
        format="%(asctime)s %(levelname)s %(message)s",
    )

    name = cfg["assistant_name"]
    tts = make_tts(cfg)
    tts_lock = threading.Lock()

    def speak(text):
        logging.info("SPEAK: %s", text)
        with tts_lock:
            tts.speak(text)

    def speak_stream(sentences):
        logging.info("SPEAK-STREAM: start")
        with tts_lock:
            for sentence in sentences:
                tts.speak(sentence)

    memory = Memory(DATA / "memory.txt")
    brain = Brain(cfg["ollama"], lambda: system_prompt(name, memory.facts))
    stt = Transcriber(cfg["stt"])
    store = ReminderStore(DATA / "reminders.json")
    ReminderChecker(cfg["reminders"], store, speak).start()
    skills = SkillManager(cfg)
    kb = KnowledgeBase(cfg)
    kb.start()

    muted_file = DATA / "muted.flag"
    state = {"muted": muted_file.exists()}

    mic = Microphone(cfg["audio"])
    wake = WakeWord(cfg["wake_word"])
    mic.start()
    logging.info("Max started.")

    firstboot = DATA / "firstboot.done"
    if not firstboot.exists():
        try:
            speak(
                f"Hi there. My name is {name}, and starting today, I live on this laptop. "
                "I'm your best friend now. I can set reminders for you, keep an eye on your "
                "computer, and remember everything you tell me about yourself."
            )
            speak("So we start as friends. What should I call you?")
            your_name = stt.transcribe(record_command(mic, cfg["audio"]))
            if your_name:
                memory.add(f"my best friend's name is {your_name}")
                speak(f"Nice to meet you, {your_name}. I won't forget that.")
            else:
                speak("No worries, you can tell me later. Just say: remember that my name is...")
        except Exception:
            logging.exception("first boot failed")
        firstboot.touch()

    try:
        speak(f"{daypart_greeting(datetime.now())}. {name} here. Say the wake word to talk to me.")
    except Exception:
        logging.exception("greeting failed")

    while True:
        try:
            wake.wait(mic)
            news = kb.collect_pending()
            if news and not state["muted"]:
                speak("While you were away, I learned something new about " + ", ".join(news[:3]) + ".")
            audio = record_command(mic, cfg["audio"])
            text = stt.transcribe(audio)
            if not text:
                continue
            logging.info("HEARD: %s", text)
            low = text.lower()
            now = datetime.now()

            if state["muted"]:
                if "unmute" in low:
                    state["muted"] = False
                    muted_file.unlink(missing_ok=True)
                    speak("I'm back.")
                continue

            if "shutdown protocol" in low or "kill switch" in low:
                speak("Shutting down. See you soon.")
                break

            if "unmute" in low:
                speak("I'm not muted right now.")
                continue

            if "mute" in low or "go quiet" in low:
                state["muted"] = True
                muted_file.touch()
                speak("Going quiet. Use the wake word and say unmute to bring me back.")
                continue

            if "your name" in low or "who are you" in low:
                speak(
                    f"I'm {name}. I live on this laptop, I'm your best friend, "
                    "and I take care of you."
                )
                continue

            if "remember that" in low:
                fact = low.split("remember that", 1)[1].strip(" ,.")
                if memory.add(fact):
                    speak("Got it. Locked in.")
                else:
                    speak("I caught that you want me to remember something, but not what.")
                continue

            if "what do you remember" in low or "what do you know about me" in low:
                speak(memory.describe())
                continue

            if "forget everything" in low or "wipe your memory" in low:
                memory.clear()
                speak("Done. My memory of you is blank. Fresh start.")
                continue

            if "remind me" in low:
                due, what = parse_reminder(low, now)
                if due and what:
                    store.add(due, what)
                    speak(f"Got it. I'll remind you: {what}.")
                else:
                    speak(
                        "I caught the reminder but not the time. "
                        "Try: remind me to stretch in 20 minutes."
                    )
                continue

            if "reminders" in low and ("what" in low or "my" in low or "any" in low):
                speak(store.describe())
                continue

            if "check my computer" in low or "disk space" in low or "storage" in low:
                speak(disk_report())
                continue

            if "password" in low:
                speak(
                    "For safety, don't say passwords out loud. "
                    "Use the check password script instead. It's in your Max folder."
                )
                continue

            if "unload your brain" in low or "save memory" in low:
                brain.unload()
                speak("Brain parked to save memory. Say anything to wake it up.")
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

            if "look up" in low or "research" in low or "search online" in low:
                topic = re.sub(r".*?(?:look up|research|search online)", "", low).strip(" ,.?")
                topic = topic.replace("online", "").strip(" ,.?")
                if not topic:
                    speak("Look up what? Say: look up, then the topic.")
                    continue
                speak("Checking the internet. One moment.")
                speak(kb.look_up(topic))
                continue

            if "what do you know about" in low:
                topic = low.split("what do you know about", 1)[1].strip(" ,.?")
                found = kb.recall(topic)
                speak(
                    found
                    if found
                    else f"I don't know anything about {topic} yet. Say: look up {topic} online."
                )
                continue

            mood_note = detect_mood(low)
            try:
                speak_stream(brain.reply_stream(text, mood_note))
            except Exception:
                logging.exception("brain error")
                try:
                    speak_stream(brain.reply_stream(text, mood_note))
                except Exception:
                    speak("My brain service isn't answering. Make sure Ollama is running.")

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
