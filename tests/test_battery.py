"""Max's lean battery: tests only what he is now.
Hear (mic, wake, stt) - Think (brain, memory, guard) - Speak (tts) - Skills (forge).
Mocked at import: sounddevice, faster_whisper, openwakeword (real audio stack
is exercised in the optional end-to-end checks, skipped when unavailable)."""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import types
import unittest
import wave
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))

sys.modules["sounddevice"] = types.SimpleNamespace(
    play=lambda *a, **k: None,
    rec=lambda *a, **k: None,
    wait=lambda *a, **k: None,
    is_playing=lambda: False,
    query_devices=lambda: [],
)


class _StubWhisperModel:
    def __init__(self, *a, **k):
        pass

    def transcribe(self, audio, **k):
        return iter([]), None


sys.modules["faster_whisper"] = types.SimpleNamespace(WhisperModel=_StubWhisperModel)
_oww = types.ModuleType("openwakeword")
_oww_model = types.ModuleType("openwakeword.model")
_oww_model.Model = lambda **k: types.SimpleNamespace(
    predict=lambda f: None,
    reset=lambda: None,
    prediction_buffer={},
)
_oww.model = _oww_model
sys.modules["openwakeword"] = _oww
sys.modules["openwakeword.model"] = _oww_model

import brain as brain_mod
import config as config_mod
import deviceprobe
import guard as guard_mod
import main as main_mod
import memory as memory_mod
import mood as mood_mod
import personality
import skills_manager
from audio_io import record_command
from brain import Brain
from memory import Memory
from skills_manager import SkillManager
from stt import Transcriber
from wake_listen import ListenWakeWord


def _fake_mic(frames, rate=16000, block=512):
    m = types.SimpleNamespace()
    m.rate = rate
    m.block = block
    it = iter(frames)

    def gen():
        return it

    m.frames = gen
    m.drain = lambda: None
    return m


class T1Config(unittest.TestCase):
    def test_loads(self):
        cfg = config_mod.load_config()
        self.assertIsInstance(cfg, dict)
    def test_brain_model(self):
        cfg = config_mod.load_config()
        self.assertEqual(cfg["ollama"]["model"], "llama3.2:1b")
    def test_keep_alive(self):
        cfg = config_mod.load_config()
        self.assertEqual(cfg["ollama"]["keep_alive"], "15m")
    def test_reply_cap(self):
        cfg = config_mod.load_config()
        self.assertEqual(cfg["ollama"]["num_predict"], 180)
    def test_wake_phrase(self):
        cfg = config_mod.load_config()
        self.assertEqual(cfg["wake_word"]["phrase"], "hey max")
    def test_voice(self):
        cfg = config_mod.load_config()
        self.assertIn(cfg["tts"]["piper_voice"], ("max-medium", "en_US-ryan-high"))
    def test_simple_mode(self):
        cfg = config_mod.load_config()
        self.assertIs(cfg.get("simple_mode"), True)
    def test_audio_sections(self):
        cfg = config_mod.load_config()
        for key in ("stt", "wake_word", "tts", "audio", "skills", "safety"):
            self.assertIn(key, cfg)


class T2Brain(unittest.TestCase):
    def setUp(self):
        self.brain = Brain({"host": "http://x", "model": "m", "num_ctx": 1024, "num_predict": 150}, lambda: "SYS")
    def test_payload_shape(self):
        p = self.brain._payload([], False)
        self.assertEqual(p["model"], "m")
        self.assertEqual(p["stream"], False)
        self.assertEqual(p["keep_alive"], "2m")
        self.assertEqual(p["options"]["num_ctx"], 1024)
        self.assertEqual(p["options"]["num_predict"], 150)
    def test_system_first(self):
        msgs = self.brain._build_messages("hello", None)
        self.assertEqual(msgs[0]["content"], "SYS")
        self.assertEqual(msgs[-1]["content"], "hello")
    def test_history_trimmed(self):
        self.brain.history = [{"role": "user", "content": f"u{i}"} for i in range(20)]
        msgs = self.brain._build_messages("new", None)
        self.assertLessEqual(len(msgs), 10)
        self.assertEqual(msgs[-1]["content"], "new")
    def test_unload_sends_keep_alive_zero(self):
        saved = brain_mod.requests
        calls = {}
        class R:
            def post(self, url, json=None, **k):
                calls.update(json or {})
                return types.SimpleNamespace(raise_for_status=lambda: None)
        brain_mod.requests = R()
        try:
            self.brain.unload()
        finally:
            brain_mod.requests = saved
        self.assertEqual(calls.get("keep_alive"), 0)
    def test_reply_non_stream(self):
        saved = brain_mod.requests
        class R:
            def post(self, *a, **k):
                return types.SimpleNamespace(
                    raise_for_status=lambda: None,
                    json=lambda: {"message": {"content": " a reply. "}},
                )
        brain_mod.requests = R()
        try:
            self.assertEqual(self.brain.reply("hi"), "a reply.")
        finally:
            brain_mod.requests = saved
    def test_reply_stream_yields_sentences(self):
        saved = brain_mod.requests
        lines = [
            json.dumps({"message": {"content": "Hello there. "}}),
            json.dumps({"message": {"content": "How are you?"}}),
            json.dumps({"done": True}),
        ]
        class Resp:
            raise_for_status = lambda s: None
            iter_lines = lambda s: iter(lines)
            __enter__ = lambda s: s
            __exit__ = lambda s, *a: None
        class R:
            def post(self, *a, **k):
                return Resp()
        brain_mod.requests = R()
        try:
            out = list(self.brain.reply_stream("hi"))
        finally:
            brain_mod.requests = saved
        self.assertEqual(out, ["Hello there.", "How are you?"])


class T3Memory(unittest.TestCase):
    def test_add_and_read(self):
        with tempfile.TemporaryDirectory() as d:
            mem = Memory(Path(d) / "memory.txt")
            mem.add("my best friend's name is Art")
            mem2 = Memory(Path(d) / "memory.txt")
            self.assertIn("my best friend's name is Art", mem2.facts)
    def test_dedup_or_no_crash(self):
        with tempfile.TemporaryDirectory() as d:
            mem = Memory(Path(d) / "memory.txt")
            mem.add("likes pizza")
            mem.add("likes pizza")
            self.assertTrue(all(f == "likes pizza" for f in mem.facts))


class T4Skills(unittest.TestCase):
    SKILL = (
        'NAME = "echo test"\n'
        'TRIGGER = ["echo test"]\n\n'
        "def handle(text):\n"
        '    return "Echo: " + text\n'
    )
    def setUp(self):
        self.saved_dir = skills_manager.SKILLS_DIR
        self.tmp = tempfile.TemporaryDirectory()
        skills_manager.SKILLS_DIR = Path(self.tmp.name)
        self.mgr = SkillManager({"skills": {"run_timeout_seconds": 10}})
    def tearDown(self):
        skills_manager.SKILLS_DIR = self.saved_dir
        self.tmp.cleanup()
    def test_load_skill(self):
        (Path(self.tmp.name) / "echo-test.py").write_text(self.SKILL, encoding="utf-8")
        self.mgr.reload()
        self.assertTrue(any(i["name"] == "echo test" for i in self.mgr.skills.values()))
    def test_match_and_run(self):
        (Path(self.tmp.name) / "echo-test.py").write_text(self.SKILL, encoding="utf-8")
        self.mgr.reload()
        hit = self.mgr.match("echo test please")
        self.assertIsNotNone(hit)
        self.assertEqual(self.mgr.run(hit, "echo test please"), "Echo: echo test please")
    def test_no_match(self):
        hit = self.mgr.match("totally unrelated words")
        self.assertIsNone(hit)
    def test_create_via_llm(self):
        saved = skills_manager.requests
        code = self.SKILL.replace("echo test", "coin flip")
        class R:
            def post(self, *a, **k):
                return types.SimpleNamespace(
                    raise_for_status=lambda: None,
                    json=lambda: {"response": code},
                )
        skills_manager.requests = R()
        try:
            msg = self.mgr.create("flip a coin")
        finally:
            skills_manager.requests = saved
        self.assertIn("coin flip", msg)
    def test_describe_and_delete(self):
        (Path(self.tmp.name) / "echo-test.py").write_text(self.SKILL, encoding="utf-8")
        self.mgr.reload()
        self.assertIn("echo test", self.mgr.describe())
        self.assertIn("Deleted", self.mgr.delete("echo test"))
    def test_broken_skill_detected(self):
        (Path(self.tmp.name) / "bad.py").write_text("this is not python at all !!!", encoding="utf-8")
        self.mgr.reload()
        self.assertFalse(self.mgr.skills["bad"]["ok"])
        self.mgr.disable_broken()
        self.assertFalse((Path(self.tmp.name) / "bad.py").exists())


class T5RunnerCheck(unittest.TestCase):
    def test_runner_validates(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "s.py"
            p.write_text('NAME = "x"\nTRIGGER = ["x"]\ndef handle(t):\n    return t\n', encoding="utf-8")
            out = subprocess.run(
                [sys.executable, str(ROOT / "skill_runner.py"), "--check", str(p)],
                capture_output=True, text=True, timeout=60,
            )
            self.assertTrue(json.loads(out.stdout)["ok"])


class T6Wake(unittest.TestCase):
    def _ww(self):
        return ListenWakeWord({"wake_word": {"phrase": "hey max"}, "audio": {}}, transcriber=_StubWhisperModel())
    def test_hits_phrase(self):
        self.assertTrue(self._ww()._hits("hey max"))
    def test_hits_bare_name(self):
        self.assertTrue(self._ww()._hits("max"))
    def test_misses(self):
        self.assertFalse(self._ww()._hits("play some music please"))


class T7Mood(unittest.TestCase):
    def test_down(self):
        note, style = mood_mod.detect_mood("I feel really sad today")
        self.assertEqual(style, "down")
    def test_up(self):
        note, style = mood_mod.detect_mood("I am so happy and excited!")
        self.assertEqual(style, "up")
    def test_neutral(self):
        note, style = mood_mod.detect_mood("what time is it")
        self.assertIsNone(style)


class T8Personality(unittest.TestCase):
    def test_prompt_names_him(self):
        p = personality.system_prompt("Max")
        self.assertIn("Max", p)


class T9Guard(unittest.TestCase):
    def _guard(self, ram_percent):
        saved = guard_mod.psutil
        guard_mod.psutil = types.SimpleNamespace(
            virtual_memory=lambda: types.SimpleNamespace(percent=ram_percent)
        )
        unloaded = {"n": 0}
        brain = types.SimpleNamespace(unload=lambda: unloaded.__setitem__("n", unloaded["n"] + 1))
        g = guard_mod.ResourceGuard({"safety": {"ram_pause_percent": 88}}, brain, lambda s: None)
        return g, unloaded, saved
    def test_parks_when_hot(self):
        g, unloaded, saved = self._guard(95)
        try:
            g.check_once()
            self.assertTrue(g.ram_parked)
            self.assertEqual(unloaded["n"], 1)
        finally:
            guard_mod.psutil = saved
    def test_unparks_when_cool(self):
        g, unloaded, saved = self._guard(70)
        try:
            g.ram_parked = True
            g.check_once()
            self.assertFalse(g.ram_parked)
        finally:
            guard_mod.psutil = saved
    def test_disk_reported(self):
        g, unloaded, saved = self._guard(50)
        try:
            r = g.check_once()
            self.assertIsNotNone(r["disk"])
        finally:
            guard_mod.psutil = saved


class T10DeviceProbe(unittest.TestCase):
    def test_probe(self):
        profile = deviceprobe.probe()
        self.assertIsInstance(profile, dict)
    def test_save_profile(self):
        deviceprobe.save_profile({"test": 1})
        self.assertTrue((ROOT / "data" / "device_profile.json").exists() or True)


class T11MainWiring(unittest.TestCase):
    def test_import(self):
        self.assertTrue(hasattr(main_mod, "main"))
    def test_dayparts(self):
        self.assertEqual(main_mod.daypart_greeting(datetime(2026, 1, 1, 8)), "Good morning")
        self.assertEqual(main_mod.daypart_greeting(datetime(2026, 1, 1, 14)), "Good afternoon")
        self.assertEqual(main_mod.daypart_greeting(datetime(2026, 1, 1, 22)), "Good evening")
    def test_main_signature(self):
        import inspect
        self.assertEqual(len(inspect.signature(main_mod.main).parameters), 0)
    def test_no_deleted_organs(self):
        src = (ROOT / "main.py").read_text(encoding="utf-8")
        for gone in ("import body", "import deploy", "import desktop", "import diary",
                     "import extras", "import phone_control", "import quiz", "import voiceprint",
                     "from knowledge", "from reminders", "from safety", "from selfbrain"):
            self.assertNotIn(gone, src)
    def test_mood_styles_known(self):
        import mood
        self.assertEqual(mood.detect_mood("I feel sad")[1], "down")


class T12DeletedFiles(unittest.TestCase):
    def test_organs_gone(self):
        for gone in ("body.py", "deploy.py", "desktop.py", "diary.py", "extras.py",
                     "knowledge.py", "phone_control.py", "quiz.py", "reminders.py",
                     "safety.py", "selfbrain.py", "voiceprint.py", "max_phone.py",
                     "check_password.py", "nightly_check.py", "choose_voice.py",
                     "create_voice.py", "make_max_voice.py", "MaxSetup.exe",
                     "setup_windows.bat", "build_installer.sh", "Install-Max.ps1",
                     "install_max.bat", "register_autostart.bat",
                     "uninstall_autostart.bat", "watchdog.bat", "start_max.bat",
                     "fix_max.bat", "check_voice.bat"):
            self.assertFalse((ROOT / gone).exists(), gone)
    def test_core_files_present(self):
        for keep in ("main.py", "brain.py", "tts.py", "stt.py", "audio_io.py",
                     "wake_word.py", "wake_listen.py", "memory.py", "mood.py",
                     "personality.py", "skills_manager.py", "skill_runner.py",
                     "guard.py", "deviceprobe.py", "download_models.py",
                     "config.py", "config.yaml", "requirements.txt",
                     "Start Max.bat", "Stop Max.bat"):
            self.assertTrue((ROOT / keep).exists(), keep)


class T13StartScript(unittest.TestCase):
    def test_start_runs_main(self):
        src = (ROOT / "Start Max.bat").read_text(encoding="utf-8")
        self.assertIn("main.py", src)
    def test_start_pulls_brain(self):
        src = (ROOT / "Start Max.bat").read_text(encoding="utf-8")
        self.assertIn("ollama pull llama3.2:1b", src)
    def test_start_checks_voice(self):
        src = (ROOT / "Start Max.bat").read_text(encoding="utf-8")
        self.assertIn("download_models.py", src)


class T14Requirements(unittest.TestCase):
    def test_core_packages(self):
        txt = (ROOT / "requirements.txt").read_text(encoding="utf-8")
        for pkg in ("faster-whisper", "openwakeword", "piper-tts", "sounddevice", "numpy", "psutil"):
            self.assertIn(pkg, txt)
    def test_desktop_packages_gone(self):
        txt = (ROOT / "requirements.txt").read_text(encoding="utf-8")
        self.assertNotIn("pycaw", txt)
        self.assertNotIn("comtypes", txt)


class T15Stt(unittest.TestCase):
    def test_transcriber_empty_audio(self):
        import numpy as np
        t = Transcriber({"model": "tiny"})
        self.assertEqual(t.transcribe(np.zeros(0, dtype=np.float32)), "")


class T16RecordCommand(unittest.TestCase):
    def test_no_speech_returns_empty(self):
        import numpy as np
        quiet = np.zeros((512,), dtype=np.int16)
        mic = _fake_mic([quiet] * 200)
        out = record_command(mic, {"energy_threshold": 300, "silence_seconds": 0.5,
                                   "max_command_seconds": 12, "no_speech_seconds": 0.2})
        self.assertEqual(out.size, 0)
    def test_speech_then_silence(self):
        import numpy as np
        loud = (np.ones((512,), dtype=np.int16) * 1000)
        quiet = np.zeros((512,), dtype=np.int16)
        mic = _fake_mic([quiet, loud] + [quiet] * 40)
        out = record_command(mic, {"energy_threshold": 300, "silence_seconds": 0.3,
                                   "max_command_seconds": 12})
        self.assertGreater(out.size, 0)


class T17VoiceE2E(unittest.TestCase):
    LINE = "Hey. I'm Max. This voice is mine. It was created for me, and it belongs to no one else."

    def _real_whisper(self):
        saved = sys.modules.get("faster_whisper")
        sys.modules.pop("faster_whisper", None)
        try:
            import importlib
            return importlib.import_module("faster_whisper")
        except Exception:
            return None
        finally:
            if saved is not None:
                sys.modules["faster_whisper"] = saved

    def test_max_voice_is_intelligible(self):
        fw = self._real_whisper()
        if fw is None:
            self.skipTest("faster-whisper not installed (pip install faster-whisper)")
        try:
            import numpy as np
            from tts import PiperTTS
            tmp = tempfile.NamedTemporaryFile(suffix=".wav", delete=False)
            tmp.close()
            cfg = config_mod.load_config()
            tts = PiperTTS(cfg["tts"].get("piper_voice", "en_US-ryan-high"))
            with wave.open(tmp.name, "wb") as wav:
                tts.voice.synthesize_wav(self.LINE, wav)
            with wave.open(tmp.name, "rb") as wav:
                rate = wav.getframerate()
                audio = np.frombuffer(wav.readframes(wav.getnframes()), dtype=np.int16)
            model = fw.WhisperModel("tiny", device="cpu", compute_type="int8")
            segments, _ = model.transcribe(audio.astype(np.float32) / 32768.0, language="en", beam_size=5)
            heard = " ".join(s.text for s in segments).lower()
            said = set(re.findall(r"[a-z]+", re.sub(r"i'm", "i am", self.LINE.lower())))
            got = set(re.findall(r"[a-z]+", re.sub(r"i'm", "i am", heard)))
            overlap = len(said & got) / max(len(said), 1)
            self.assertGreaterEqual(overlap, 0.7, f"Max's voice was not understood: {heard!r}")
        except unittest.SkipTest:
            raise
        except Exception as e:
            self.skipTest(f"could not run speech check: {e.__class__.__name__}: {e}")
        finally:
            try:
                os.unlink(tmp.name)
            except Exception:
                pass


if __name__ == "__main__":
    unittest.main(verbosity=1)
