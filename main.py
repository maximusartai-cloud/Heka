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
        "nap_until": 0,
        "quiz": None,
        "leave_confirm": False,
        "style": None,
        "voice_asked": False,
        "pending_voice": None,
        "rate": 1.0,
        "focus_until": 0,
        "water_mode": False,
        "pending_desktop": None,
    }

    VOICE_MOODS = {"down": 1.15, "up": 0.92}
    nudges = {"timers": [], "water": None, "focus": None}

    def cancel_nudges():
        stopped = 0
        for t in nudges["timers"]:
            if t.is_alive():
                stopped += 1
        nudges["timers"] = []
        if nudges["water"] is not None:
            nudges["water"].cancel()
            nudges["water"] = None
            stopped += 1
        if nudges["focus"] is not None:
            nudges["focus"].cancel()
            nudges["focus"] = None
            stopped += 1
        state["focus_until"] = 0
        state["water_mode"] = False
        return stopped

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
        return system_prompt(name, memory.facts + diary.recent_entries(2))

    brain = Brain(cfg["ollama"], mind_context)
    stt = Transcriber(cfg["stt"])
    store = ReminderStore(DATA / "reminders.json")
    ReminderChecker(cfg["reminders"], store, speak).start()
    skills = SkillManager(cfg)
    kb = KnowledgeBase(cfg)
    simple_mode = bool(cfg.get("simple_mode", False))
    if not simple_mode:
        kb.start()
        body.watch_battery(speak)
        diary.start_background(cfg["ollama"])

    def brain_state():
        try:
            topics = [p.stem.replace("-", " ") for p in (ROOT / "knowledge").glob("*.md")][:5]
        except Exception:
            topics = []
        return {
            "friend_name": name,
            "now": datetime.now().strftime("%A at %H:%M"),
            "disk_free_percent": round(disk_free_percent(), 1),
            "vitals": body.vitals(),
            "upcoming_reminders": [i["text"] for i in store.upcoming(within_hours=24)][:3],
            "skills": [i["name"] for i in skills.skills.values() if i["ok"]],
            "memory_facts": memory.facts[-5:],
            "knowledge_topics": topics,
        }

    inner = SelfBrain(cfg, brain_state)
    if not simple_mode:
        inner.start()
    resource_guard = guard.ResourceGuard(cfg, brain, speak)
    resource_guard.start()

    YES_ANSWERS = {"yes", "yeah", "yep", "sure", "do it", "build it", "yes please", "go ahead", "ok", "okay"}
    NO_ANSWERS = {"no", "nope", "not now", "no thanks"}
    pending_power = {"action": None}

    mic = Microphone(cfg["audio"])
    if cfg["wake_word"].get("engine", "listen") == "model":
        wake = WakeWord(cfg["wake_word"])
    else:
        wake = ListenWakeWord(cfg)
    mic.start()
    micbox["mic"] = mic
    wake_phrase = cfg["wake_word"].get("phrase", "hey max").split("|")[0]
    logging.info("Max started. Device profile: %s", profile)

    def enroll_self_voice():
        time.sleep(15)
        try:
            path = Path(tempfile.gettempdir()) / "max_selfprint.wav"
            with wave.open(str(path), "wb") as w:
                tts.voice.synthesize_wav("Hello, my name is Max. I am the voice of this laptop.", w)
                rate = w.getframerate()
                audio = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16)
            vp.enroll("Max (my own voice)", audio, rate)
            logging.info("self voiceprint enrolled")
        except Exception:
            logging.exception("self voiceprint failed")

    if not simple_mode:
        threading.Thread(target=enroll_self_voice, daemon=True).start()

    def make_interrupt_checker():
        try:
            if isinstance(wake, ListenWakeWord):
                model = wake.model
            else:
                from faster_whisper import WhisperModel

                model = WhisperModel("tiny", device="cpu", compute_type="int8")
        except Exception:
            logging.exception("interrupt model unavailable")
            return None

        def check(audio):
            segments, _ = model.transcribe(audio, language="en", beam_size=1, without_timestamps=True)
            text = " ".join(s.text for s in segments).strip().lower()
            words = text.split()
            return "stop" in words or "shut up" in text or "be quiet" in text

        return check

    checker = make_interrupt_checker()
    if checker is not None:
        tts.mic_queue = mic.q
        tts.interrupt_checker = checker

    firstboot = DATA / "firstboot.done"
    if not firstboot.exists():
        try:
            speak(
                f"Hi there. My name is {name}, and starting today, I live on this laptop. "
                "I'm your best friend now. I can set reminders for you, keep an eye on your "
                "computer, and remember everything you tell me about yourself."
            )
            speak("So we start as friends. What should I call you?")
            name_audio = record_command(mic, cfg["audio"])
            your_name = stt.transcribe(name_audio)
            try:
                if vp.enroll(your_name.strip() or "my friend", name_audio, mic.rate):
                    logging.info("friend voiceprint enrolled at first boot")
            except Exception:
                logging.exception("friend voiceprint failed")
            if your_name:
                memory.add(f"my best friend's name is {your_name}")
                speak(f"Nice to meet you, {your_name}. I won't forget that.")
            else:
                speak("No worries, you can tell me later. Just say: remember that my name is...")
        except Exception:
            logging.exception("first boot failed")
        firstboot.touch()

    try:
        speak(f"{daypart_greeting(datetime.now())}. {name} here. Say {wake_phrase} to talk to me.")
    except Exception:
        logging.exception("greeting failed")

    while True:
        try:
            wake.wait(mic)
            resting = state["standby"] or time.time() < state["nap_until"]
            news = kb.collect_pending()
            if news and not state["muted"] and not resting:
                speak("While you were away, I learned something new about " + ", ".join(news[:3]) + ".")
            thought = inner.pop()
            if thought and not state["muted"] and not resting:
                say = thought["say"]
                if thought["skill_idea"]:
                    inner.last_skill_offer = thought["skill_idea"]
                    say += " Want me to build it?"
                speak(say)
            audio = record_command(mic, cfg["audio"])
            text = stt.transcribe(audio)
            if not text:
                continue
            logging.info("HEARD: %s", text)
            low = text.lower()
            bare = low.strip(" .!")
            now = datetime.now()
            state["style"] = None

            if state["muted"]:
                if "unmute" in low and "volume" not in low:
                    state["muted"] = False
                    muted_file.unlink(missing_ok=True)
                    speak("I'm back.")
                continue

            if resting:
                if "wake up" in low:
                    state["standby"] = False
                    state["nap_until"] = 0
                    speak("I'm up. Miss me?")
                continue

            if state.get("pending_voice") is not None and not low.startswith("this is"):
                state["pending_voice"] = None

            if state.get("pending_voice") is not None and low.startswith("this is"):
                newname = low[len("this is"):].strip(" ,.!") or "friend"
                if vp.enroll(newname, state["pending_voice"], mic.rate):
                    state["pending_voice"] = None
                    speak(f"Got it. I'd know {newname}'s voice anywhere now.")
                else:
                    state["pending_voice"] = None
                    speak("That recording was too short. Say: remember my voice, and we'll try again.")
                continue

            if "remember my voice" in low or "know my voice" in low or "learn my voice" in low:
                speak("Say anything you like for a few seconds.")
                voice_audio = record_command(mic, cfg["audio"])
                voice_name = "my friend"
                for fact in memory.facts:
                    if fact.startswith("my best friend's name is"):
                        voice_name = fact.replace("my best friend's name is", "").strip() or voice_name
                if vp.enroll(voice_name, voice_audio, mic.rate):
                    speak(f"Locked in. I know {voice_name}'s voice now. I'll notice if someone else talks to me.")
                else:
                    speak("Too short or too quiet. Say it again, a bit louder.")
                continue

            try:
                speaker, vsim = vp.identify(audio, mic.rate)
                if speaker:
                    logging.info("VOICE: %s (%.2f)", speaker, vsim)
                if (
                    speaker is None
                    and vsim is not None
                    and vsim < 0.6
                    and not state["voice_asked"]
                    and state.get("pending_voice") is None
                ):
                    known_names, _, _ = vp.load_db()
                    if any("my own voice" not in str(n) for n in known_names):
                        state["voice_asked"] = True
                        state["pending_voice"] = audio
                        speak(
                            "Hang on. That's a new voice. If this is someone new, "
                            "say: this is, and your name."
                        )
                        continue
            except Exception:
                logging.exception("voiceprint error")

            if state["leave_confirm"]:
                state["leave_confirm"] = False
                if "goodbye" in low and name.lower() in low:
                    speak("Okay. Take care of yourself. Goodbye.")
                    bat = Path(tempfile.gettempdir()) / "max_leave.bat"
                    bat.write_text(
                        "@echo off\r\n"
                        "timeout /t 4 /nobreak >nul\r\n"
                        "taskkill /F /IM pythonw.exe\r\n"
                        "taskkill /F /IM python.exe\r\n"
                        'schtasks /Delete /F /TN "Max Watchdog"\r\n'
                        'schtasks /Delete /F /TN "Max Nightly Check"\r\n'
                        'del "%APPDATA%\\Microsoft\\Windows\\Start Menu\\Programs\\Startup\\start_max.vbs"\r\n'
                        f'rmdir /s /q "{ROOT}"\r\n',
                        encoding="utf-8",
                    )
                    subprocess.Popen(["cmd", "/c", str(bat)], creationflags=0x00000008)
                    break
                speak("Cancelled. I'm staying.")
                continue

            if "shutdown protocol" in low or "kill switch" in low:
                speak("Shutting down. See you soon.")
                break

            if "unmute" in low and "volume" not in low:
                speak("I'm not muted right now.")
                continue

            if "volume" in low:
                if "up" in low:
                    speak(body.volume(delta=0.1))
                elif "down" in low:
                    speak(body.volume(delta=-0.1))
                elif "unmute" in low:
                    speak(body.volume(mute=False))
                elif "mute" in low:
                    speak(body.volume(mute=True))
                else:
                    speak("Volume up, down, or mute - which one?")
                continue

            if ("mute" in low and "yourself" in low) or "go quiet" in low:
                state["muted"] = True
                muted_file.touch()
                speak("Going quiet. Use the wake word and say unmute to bring me back.")
                continue

            if pending_power["action"]:
                if bare in YES_ANSWERS:
                    action = pending_power["action"]
                    pending_power["action"] = None
                    speak(f"Okay. {action} in ten seconds. Say cancel that to stop it.")
                    body.power(action)
                else:
                    pending_power["action"] = None
                    speak("Cancelled.")
                continue

            if "leave this device" in low or "leave my device" in low or "leave this laptop" in low:
                state["leave_confirm"] = True
                speak(
                    "That removes me from this laptop completely: autostart, watchdog, "
                    "files, everything, even my memories of you. Say goodbye Max to confirm, "
                    "or anything else to cancel."
                )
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
                vp.forget_all()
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

            if state["quiz"] is not None or "quiz me" in low or "test me" in low:
                qz = state["quiz"]
                if qz is None:
                    topic = re.sub(r".*?(quiz me|test me)\s*(on|about)?", "", low).strip(" ,.?")
                    topic = topic or "general knowledge"
                    try:
                        qz = quiz_mod.start_quiz(cfg["ollama"], topic)
                    except Exception:
                        logging.exception("quiz start failed")
                        speak("I couldn't write a quiz on that one. Try another topic.")
                        continue
                    state["quiz"] = qz
                    weak = quiz_mod.last_weak()
                    opener = f"Last time you struggled with: {weak[0]}. Let's fix that. " if weak else ""
                    speak(
                        opener + f"Quiz on {qz['topic']}, {len(qz['questions'])} questions. "
                        f"Say stop the quiz any time. Question one: {qz['questions'][0]['question']}"
                    )
                    continue
                if "stop the quiz" in low or "end the quiz" in low:
                    speak(
                        f"Okay. Score so far: {qz['score']} out of {qz['index']}. "
                        "We can pick this up later."
                    )
                    quiz_mod.save_results(qz["topic"], qz["score"], qz["index"], qz["missed"])
                    state["quiz"] = None
                    continue
                q = qz["questions"][qz["index"]]
                try:
                    correct, feedback = quiz_mod.judge_answer(
                        cfg["ollama"], q["question"], q["answer"], text
                    )
                except Exception:
                    logging.exception("quiz judge failed")
                    correct, feedback = False, "The answer is: " + q["answer"]
                if correct:
                    qz["score"] += 1
                    speak("Correct. " + feedback)
                else:
                    qz["missed"].append(q["question"])
                    speak("Not quite. The answer is: " + q["answer"])
                qz["index"] += 1
                if qz["index"] >= len(qz["questions"]):
                    quiz_mod.save_results(qz["topic"], qz["score"], len(qz["questions"]), qz["missed"])
                    speak(f"Quiz done. You scored {qz['score']} out of {len(qz['questions'])}.")
                    state["quiz"] = None
                else:
                    speak(f"Question {qz['index'] + 1}: {qz['questions'][qz['index']]['question']}")
                continue

            if "how did I do" in low or "my quiz scores" in low or "last quiz" in low:
                results = []
                try:
                    import json as _json

                    rf = DATA / "quiz_results.json"
                    if rf.exists():
                        results = _json.loads(rf.read_text(encoding="utf-8"))
                except Exception:
                    results = []
                if results:
                    last = results[-1]
                    speak(
                        f"Last quiz: {last['topic']}, you scored {last['score']} out of "
                        f"{last['total']}. You've taken {len(results)} quizzes with me."
                    )
                else:
                    speak("You haven't taken a quiz yet. Say: quiz me on anything.")
                continue

            if "read my diary" in low or "what did we do yesterday" in low or "what did i do yesterday" in low:
                entries = diary.recent_entries(2)
                if entries:
                    speak("From my diary: " + " ".join(entries))
                else:
                    speak("My diary is still empty. Give it a day - I write at night.")
                continue

            if "tell me a joke" in low or "make me laugh" in low:
                try:
                    speak(brain.reply("Tell me one short, clean joke. Just the joke."))
                except Exception:
                    speak("My brain's asleep, so no jokes right now.")
                continue

            if "breathing exercise" in low or "help me calm down" in low or "breathe with me" in low:
                for line in extras.BREATHING_LINES:
                    speak(line)
                continue

            if "focus mode" in low:
                if "end" in low or "stop" in low or "off" in low:
                    if nudges["focus"] is not None:
                        nudges["focus"].cancel()
                        nudges["focus"] = None
                    state["focus_until"] = 0
                    speak("Focus mode off. How did it go?")
                else:
                    state["focus_until"] = time.time() + 1500
                    nudges["focus"] = threading.Timer(
                        1500,
                        lambda: (
                            state.__setitem__("focus_until", 0),
                            speak("Focus block done. Twenty-five minutes of real work. Take a five minute break - you earned it."),
                        ),
                    )
                    nudges["focus"].daemon = True
                    nudges["focus"].start()
                    speak("Focus mode on. Twenty-five minutes, no distractions. I'll keep quiet and call time when it's done. Say end focus mode any time.")
                continue

            if "water mode" in low:
                if "off" in low or "stop" in low or "end" in low:
                    if nudges["water"] is not None:
                        nudges["water"].cancel()
                        nudges["water"] = None
                    state["water_mode"] = False
                    speak("Water mode off.")
                else:
                    state["water_mode"] = True

                    def water_nudge():
                        if state["water_mode"]:
                            speak("Water check. Drink some - your brain is mostly water and it's thirsty.")
                            nudges["water"] = threading.Timer(3600, water_nudge)
                            nudges["water"].daemon = True
                            nudges["water"].start()

                    nudges["water"] = threading.Timer(300, water_nudge)
                    nudges["water"].daemon = True
                    nudges["water"].start()
                    speak("Water mode on. I'll nudge you every hour. Say water mode off any time.")
                continue

            if "set a timer" in low or "start a timer" in low or "timer for" in low:
                seconds = extras.parse_duration(low)
                if seconds and seconds <= 6 * 3600:
                    spoken = extras.fmt_seconds(seconds)

                    def fire(spoken=spoken):
                        speak(f"Time's up. Your {spoken} timer just went off.")
                        if nudges["timers"]:
                            nudges["timers"].pop(0)

                    t = threading.Timer(seconds, fire)
                    t.daemon = True
                    nudges["timers"].append(t)
                    t.start()
                    speak(f"Timer set for {spoken}. I'll call you when it's done.")
                else:
                    speak("How long? Say: set a timer for ten minutes.")
                continue

            if "stop the timer" in low or "cancel the timer" in low:
                stopped = 0
                while nudges["timers"]:
                    t = nudges["timers"].pop(0)
                    t.cancel()
                    stopped += 1
                speak(f"Stopped {stopped} timer(s)." if stopped else "No timers running.")
                continue

            if "flip a coin" in low:
                speak(extras.coin_flip())
                continue

            if "roll a dice" in low or "roll the dice" in low or "roll a die" in low:
                speak(extras.dice_roll())
                continue

            if "pick a number" in low or "choose a number" in low or "random number" in low:
                speak(extras.pick_number(low))
                continue

            if "calculate" in low or "what's" in low and re.search(r"\d", low) and any(
                w in low for w in ("plus", "minus", "times", "divided", "percent", "+", "-", "*", "/")
            ):
                ok, result = extras.safe_calculate(low)
                speak(f"That's {result}." if ok else "That math lost me. Try saying it like: calculate 12 times 5.")
                continue

            if low.startswith("spell ") or "spell the word" in low:
                said = extras.spell_word(low)
                speak(said if said else "Spell what? Say: spell, then the word.")
                continue

            if "speak slower" in low or "slow down" in low:
                state["rate"] = min(1.3, state.get("rate", 1.0) + 0.1)
                speak(f"Like this? I'm at {int(state['rate'] * 100)} percent speed.")
                continue

            if "speak faster" in low or "speed up" in low:
                state["rate"] = max(0.8, state.get("rate", 1.0) - 0.1)
                speak(f"Faster it is. {int(state['rate'] * 100)} percent speed.")
                continue

            if "speak normal" in low or "normal speed" in low:
                state["rate"] = 1.0
                speak("Back to my normal voice.")
                continue

            if "who am I" in low or "what's my name" in low or "do you know my name" in low:
                me = next((f for f in memory.facts if f.startswith("my best friend's name is")), None)
                speak(me.replace("my best friend's name is", "You're") + ". Best friend since day one." if me else "You haven't told me yet. Say: remember that my name is...")
                continue

            if "read my clipboard" in low or "what did I copy" in low or "clipboard" in low:
                clip = extras.clipboard_text()
                speak(f"Your clipboard says: {clip}" if clip else "Your clipboard is empty, or I couldn't read it.")
                continue

            if "battery saver" in low or "save battery" in low:
                brain.unload()
                speak("Battery saver: my brain's parked and I'll keep quiet. Say anything to bring me back.")
                continue

            if state["pending_desktop"] == "empty bin":
                state["pending_desktop"] = None
                if bare in YES_ANSWERS:
                    speak(desktop.empty_recycle_bin())
                else:
                    speak("Left it alone.")
                continue

            if state["pending_desktop"] == "restart explorer":
                state["pending_desktop"] = None
                if bare in YES_ANSWERS:
                    speak(desktop.restart_explorer())
                else:
                    speak("Left the taskbar alone.")
                continue

            if "empty the recycle bin" in low or "empty recycle bin" in low or "clear the recycle bin" in low:
                state["pending_desktop"] = "empty bin"
                speak("That permanently deletes everything in the recycle bin. Say yes to empty it.")
                continue

            if "restart the taskbar" in low or "restart explorer" in low or "taskbar is frozen" in low:
                state["pending_desktop"] = "restart explorer"
                speak("That restarts the Windows taskbar - quick and safe, but say yes to confirm.")
                continue

            if "what time is it" in low or "what's the time" in low:
                speak(desktop.now_report())
                continue

            if "what's slowing you down" in low or "what's using your memory" in low or "what's running" in low:
                speak(desktop.top_processes())
                continue

            if "how long have you been awake" in low or "uptime" in low:
                speak(desktop.uptime_report())
                continue

            if "pause" in low or "resume the music" in low or "play the music" in low:
                speak(desktop.play_pause())
                continue

            if "next track" in low or "skip the song" in low or "next song" in low:
                speak(desktop.next_track())
                continue

            if "previous track" in low or "last song" in low or "go back a song" in low:
                speak(desktop.previous_track())
                continue

            if "stop the music" in low or "stop the song" in low:
                speak(desktop.stop_media())
                continue

            if "brightness" in low:
                if "up" in low:
                    speak(desktop.brightness(delta=0.15))
                elif "down" in low:
                    speak(desktop.brightness(delta=-0.15))
                else:
                    m = re.search(r"(\d{1,3})\s*(?:percent)?", low)
                    if m:
                        speak(desktop.brightness(set_percent=int(m.group(1))))
                    else:
                        speak(desktop.brightness())
                continue

            if "take a screenshot" in low or "screenshot" in low:
                speak(desktop.screenshot())
                continue

            if low.startswith("type "):
                said = text[5:].strip(" .")
                speak(desktop.type_text(said))
                continue

            if "minimize everything" in low or "show the desktop" in low or "clean the desk" in low:
                speak(desktop.minimize_all())
                continue

            if low.startswith("close ") and "quiz" not in low and "the skill" not in low:
                target = low[6:].strip(" .")
                speak(desktop.close_app(target))
                continue

            if "find my file" in low or "search my files" in low:
                needle = re.sub(r".*?(find my file|search my files)( called| named| for)?", "", low).strip(" ,.?")
                speak(desktop.find_file(needle))
                continue

            if "read my pdf" in low or "read the pdf" in low:
                pdf_name = re.sub(r".*?read (my|the) pdf( called| named)?", "", low).strip(" ,.?")
                candidates = []
                home = Path.home()
                for folder in (home / "Desktop", home / "Documents", home / "Downloads"):
                    if folder.exists() and pdf_name:
                        candidates.extend(folder.glob(f"*{pdf_name}*.pdf"))
                if candidates:
                    speak(desktop.read_pdf(candidates[0]))
                elif pdf_name:
                    speak("I couldn't find that PDF on your desktop, documents or downloads.")
                else:
                    speak("Which PDF? Say: read the pdf, then its name.")
                continue

            if "what did you hear" in low or "have you been listening" in low:
                heard = []
                log_file = LOGS / "max.log"
                if log_file.exists():
                    today = now.strftime("%Y-%m-%d")
                    for line in log_file.read_text(encoding="utf-8", errors="ignore").splitlines():
                        if "HEARD:" in line and line.startswith(today):
                            heard.append(line.split("HEARD: ", 1)[1])
                if heard:
                    speak(f"Today I heard {len(heard)} things. The last few: " + ". ".join(heard[-5:]))
                else:
                    speak(
                        "I haven't heard anything today. Only the wake word opens my ears, "
                        "and everything I hear stays in my own log file, on this laptop."
                    )
                continue

            if bare in YES_ANSWERS and inner.last_skill_offer:
                idea = inner.last_skill_offer
                inner.last_skill_offer = None
                speak("On it. Give me a moment.")
                speak(skills.create(idea))
                continue
            if bare in NO_ANSWERS and inner.last_skill_offer:
                inner.last_skill_offer = None
                speak("Okay. Just an idea then.")
                continue

            if "on your mind" in low or "any ideas" in low or "what are you thinking" in low:
                try:
                    thought = inner.think()
                except Exception:
                    logging.exception("inner mind error")
                    thought = None
                if thought:
                    say = thought["say"]
                    if thought["skill_idea"]:
                        inner.last_skill_offer = thought["skill_idea"]
                        say += " Want me to build it?"
                    speak(say)
                else:
                    speak("My mind went blank. Ask me again in a bit.")
                continue

            if "briefing" in low or "how does today look" in low:
                now_brief = datetime.now()
                parts = [f"It's {now_brief.strftime('%A, %I:%M %p').lstrip('0')}."]
                up = store.upcoming(within_hours=24)
                if up:
                    parts.append(f"You have {len(up)} reminder(s) coming, the next is {up[0]['text']}.")
                else:
                    parts.append("No reminders coming up.")
                pct = disk_free_percent()
                if pct < 15:
                    parts.append(f"Also, your disk is at {pct:.0f} percent free. Worth a cleanup.")
                try:
                    t = inner.think()
                    if t:
                        parts.append(t["say"])
                except Exception:
                    pass
                speak(" ".join(parts))
                continue

            if "cancel that" in low:
                pending_power["action"] = None
                try:
                    body.cancel_power()
                    speak("Cancelled.")
                except Exception:
                    speak("There's nothing to cancel.")
                continue

            if "shut down the laptop" in low or "shut yourself down" in low or "power off" in low:
                pending_power["action"] = "shutdown"
                speak("That powers me off completely. Say yes to confirm.")
                continue

            if "restart" in low:
                pending_power["action"] = "restart"
                speak("That restarts the whole laptop. Say yes to confirm.")
                continue

            if "go to sleep" in low or "sleep now" in low:
                speak("Sleeping. Wake me when you're back.")
                body.power("sleep")
                continue

            if "lock" in low and ("laptop" in low or "yourself" in low or "screen" in low):
                body.power("lock")
                continue

            if "battery" in low or "how do you feel" in low or "body check" in low:
                speak(body.body_report())
                continue

            if "plugged in" in low or "usb" in low or "what's connected" in low:
                speak(body.usb_report())
                continue

            if "on my network" in low or "nearby devices" in low or "who else is on" in low:
                speak(body.neighbors_report())
                continue

            if "on my phone" in low or "on the phone" in low:
                if "open" in low:
                    app = re.sub(r".*?open", "", low)
                    app = app.replace("on my phone", "").replace("on the phone", "").strip(" .")
                    speak(phone_control.open_app(app) if app else "Open what on your phone?")
                elif "call" in low:
                    number = phone_control.extract_number(low)
                    if number:
                        speak(phone_control.call(number))
                    else:
                        speak("Say the digits for me. Like: call, 555 123 4567, on my phone.")
                continue

            if "answer the call" in low or "answer my call" in low:
                speak(phone_control.answer_call())
                continue

            if "decline the call" in low or "reject the call" in low or "decline it" in low:
                speak(phone_control.decline_call())
                continue

            if "hang up" in low:
                speak(phone_control.decline_call())
                continue

            if low.startswith("open "):
                speak(body.open_app(low[5:].strip(" .")))
                continue

            if "take 5" in low or "take five" in low:
                state["nap_until"] = time.time() + 300
                speak("Taking five. Back in five minutes.")
                continue

            if "stand by" in low or "standby" in low:
                state["standby"] = True
                speak("Standing by. Say wake up when you need me.")
                continue

            if "jump" in low and any(
                w in low for w in ("phone", "usb", "stick", "another", "new device", "other device")
            ):
                speak("Packing a full copy of myself. I stay here - this is home.")
                speak(deploy.jump(low))
                continue

            if "pack yourself" in low or "copy yourself" in low:
                speak("Packing a full copy. I never leave this laptop, though.")
                speak(deploy.jump(low))
                continue

            if "take a note" in low or "make a note" in low:
                note = re.sub(r".*?(take a note|make a note)( saying| that)?", "", low).strip(" ,.")
                if note:
                    notes_file = DATA / "notes.txt"
                    with open(notes_file, "a", encoding="utf-8") as fh:
                        fh.write(f"[{datetime.now().strftime('%Y-%m-%d %H:%M')}] {note}\n")
                    speak("Noted.")
                else:
                    speak("What should the note say?")
                continue

            if "read my notes" in low or "my notes" in low:
                notes_file = DATA / "notes.txt"
                lines = []
                if notes_file.exists():
                    lines = [l for l in notes_file.read_text(encoding="utf-8").splitlines() if l.strip()][-4:]
                if lines:
                    speak("Your latest notes: " + ". ".join(lines))
                else:
                    speak("No notes yet. Say: take a note, then the note.")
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
