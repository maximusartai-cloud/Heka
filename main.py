import logging
import sys
import threading
from datetime import datetime
from pathlib import Path

from audio_io import Microphone, record_command
from brain import Brain
from config import ROOT, load_config
from personality import system_prompt
from reminders import ReminderChecker, ReminderStore, parse_reminder
from safety import disk_report
from stt import Transcriber
from tts import make_tts
from wake_word import WakeWord

DATA = ROOT / "data"
LOGS = ROOT / "logs"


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

    brain = Brain(cfg["ollama"], system_prompt(name))
    stt = Transcriber(cfg["stt"])
    store = ReminderStore(DATA / "reminders.json")
    ReminderChecker(cfg["reminders"], store, speak).start()

    muted_file = DATA / "muted.flag"
    state = {"muted": muted_file.exists()}

    mic = Microphone(cfg["audio"])
    wake = WakeWord(cfg["wake_word"])
    mic.start()
    logging.info("Max started.")

    try:
        speak(f"{name} online. Say the wake word to talk to me.")
    except Exception:
        logging.exception("greeting failed")

    while True:
        try:
            wake.wait(mic)
            audio = record_command(mic, cfg["audio"])
            text = stt.transcribe(audio)
            if not text:
                continue
            logging.info("HEARD: %s", text)
            low = text.lower()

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

            if "remind me" in low:
                due, what = parse_reminder(low, datetime.now())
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

            try:
                reply = brain.reply(text)
            except Exception:
                logging.exception("brain error")
                reply = (
                    "My brain service isn't answering. "
                    "Make sure Ollama is running, then try again."
                )
            speak(reply)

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
