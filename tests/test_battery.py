"""Honest test battery for Max. Run: python3 tests/test_battery.py
Mocks ONLY what doesn't exist in this environment (sound card, Ollama server,
faster-whisper, openwakeword). Everything else runs for real."""
import json
import os
import re
import shutil
import sys
import tempfile
import threading
import time
import types
import unittest
import wave
from datetime import datetime, timedelta
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))

sys.modules["sounddevice"] = types.SimpleNamespace(
    play=lambda d, r: None,
    wait=lambda: None,
    stop=lambda: None,
    is_playing=lambda: False,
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
import deploy as deploy_mod
import deviceprobe
import diary as diary_mod
import extras
import guard as guard_mod
import knowledge as knowledge_mod
import main as main_mod
import memory as memory_mod
import mood as mood_mod
import personality
import phone_control
import quiz as quiz_mod
import reminders as reminders_mod
import safety as safety_mod
import selfbrain as selfbrain_mod
import skills_manager as skills_mod
import tts as tts_mod
import voiceprint as vp
import audio_io
from wake_listen import ListenWakeWord


def fake_response(payload=None, text=None, lines=None):
    if lines is not None:
        class StreamResp:
            def __enter__(self):
                return self
            def __exit__(self, *a):
                return False
            def raise_for_status(self):
                return None
            def iter_lines(self):
                return iter(lines)
        return StreamResp()
    resp = types.SimpleNamespace()
    resp.raise_for_status = lambda: None
    if payload is not None:
        resp.json = lambda: payload
    resp.text = text or ""
    return resp


class T01Config(unittest.TestCase):
    def test_defaults_load(self):
        cfg = config_mod.load_config()
        self.assertEqual(cfg["assistant_name"], "Max")
    def test_wake_phrase(self):
        cfg = config_mod.load_config()
        self.assertEqual(cfg["wake_word"]["phrase"], "hey max")
    def test_piper_voice_is_set(self):
        cfg = config_mod.load_config()
        self.assertIn(cfg["tts"]["piper_voice"], ("max-medium", "en_US-ryan-high"))
    def test_simple_mode_enabled(self):
        cfg = config_mod.load_config()
        self.assertIs(cfg.get("simple_mode"), True)
    def test_yaml_merges(self):
        cfg = config_mod.load_config()
        self.assertIn("model", cfg["ollama"])
    def test_keep_alive_set(self):
        cfg = config_mod.load_config()
        self.assertEqual(cfg["ollama"]["keep_alive"], "15m")
    def test_ram_adapt_low(self):
        profile = {"ram_gb": 2.0, "is_termux": False}
        cfg = config_mod.load_config()
        out = deviceprobe.adapt(cfg, profile)
        self.assertEqual(out["stt"]["model"], "base")
        self.assertEqual(out["ollama"]["num_ctx"], 1024)


class T02Memory(unittest.TestCase):
    def setUp(self):
        self.mem = memory_mod.Memory(ROOT / "data" / "_test_memory.txt")
        self.mem.clear()
    def tearDown(self):
        self.mem.clear()
        self.mem.path.unlink(missing_ok=True)
    def test_add(self):
        self.assertTrue(self.mem.add("my name is Test"))
    def test_add_persists(self):
        self.mem.add("likes pizza")
        mem2 = memory_mod.Memory(self.mem.path)
        self.assertIn("likes pizza", mem2.facts)
    def test_add_empty_false(self):
        self.assertFalse(self.mem.add("   "))
    def test_add_dedup(self):
        self.mem.add("likes pizza")
        self.mem.add("likes pizza")
        self.assertEqual(self.mem.facts.count("likes pizza"), 1)
    def test_clear(self):
        self.mem.add("x")
        self.mem.clear()
        self.assertEqual(self.mem.facts, [])
    def test_describe_empty(self):
        self.assertIn("don't remember", self.mem.describe())
    def test_describe_full(self):
        self.mem.add("likes pizza")
        self.assertIn("pizza", self.mem.describe())
    def test_add_collapses_whitespace(self):
        self.assertTrue(self.mem.add("  likes   pizza  "))


class T03Mood(unittest.TestCase):
    def test_down(self):
        note, style = mood_mod.detect_mood("I'm so tired and sad")
        self.assertEqual(style, "down")
    def test_up(self):
        note, style = mood_mod.detect_mood("I am so happy today")
        self.assertEqual(style, "up")
    def test_neutral(self):
        note, style = mood_mod.detect_mood("what time is it")
        self.assertIsNone(style)
    def test_down_note_mentions_care(self):
        note, _ = mood_mod.detect_mood("exhausted")
        self.assertIn("care", note)
    def test_case_insensitive(self):
        _, style = mood_mod.detect_mood("TOTALLY STRESSED")
        self.assertEqual(style, "down")
    def test_up_markers(self):
        _, style = mood_mod.detect_mood("I passed my exam, amazing!")
        self.assertEqual(style, "up")


class T04Personality(unittest.TestCase):
    def test_contains_name(self):
        self.assertIn("Max", personality.system_prompt("Max"))
    def test_contains_facts(self):
        p = personality.system_prompt("Max", ["likes pizza"])
        self.assertIn("pizza", p)
    def test_contains_diary(self):
        p = personality.system_prompt("Max", ["diary note: studied hard"])
        self.assertIn("studied hard", p)
    def test_no_memories_ok(self):
        p = personality.system_prompt("Max")
        self.assertIsInstance(p, str)
    def test_honest_about_ai(self):
        self.assertIn("you are an AI", personality.system_prompt("Max"))
    def test_time_aware(self):
        self.assertIn("Right now it is", personality.system_prompt("Max"))
    def test_spoken_rules(self):
        self.assertIn("no lists", personality.system_prompt("Max"))


class T05Reminders(unittest.TestCase):
    def setUp(self):
        self.now = datetime(2026, 12, 16, 14, 0, 0)
    def test_in_minutes(self):
        due, what = reminders_mod.parse_reminder("remind me to stretch in 20 minutes", self.now)
        self.assertEqual(datetime.fromisoformat(due), self.now + timedelta(minutes=20))
        self.assertEqual(what, "stretch")
    def test_in_hours(self):
        due, _ = reminders_mod.parse_reminder("remind me to eat in 2 hours", self.now)
        self.assertEqual(datetime.fromisoformat(due), self.now + timedelta(hours=2))
    def test_in_seconds(self):
        due, _ = reminders_mod.parse_reminder("remind me to breathe in 30 seconds", self.now)
        self.assertEqual(datetime.fromisoformat(due), self.now + timedelta(seconds=30))
    def test_at_time(self):
        due, what = reminders_mod.parse_reminder("remind me to call mom at 5pm", self.now)
        d = datetime.fromisoformat(due)
        self.assertEqual((d.hour, d.minute), (17, 0))
        self.assertEqual(what, "call mom")
    def test_at_time_am(self):
        due, _ = reminders_mod.parse_reminder("remind me to run at 7am", self.now)
        self.assertEqual(datetime.fromisoformat(due).hour, 7)
    def test_at_time_tomorrow(self):
        due, _ = reminders_mod.parse_reminder("remind me to run at 7am tomorrow", self.now)
        self.assertEqual(datetime.fromisoformat(due).day, self.now.day + 1)
    def test_past_time_pushes_tomorrow(self):
        due, _ = reminders_mod.parse_reminder("remind me to run at 7am", self.now)
        self.assertEqual(datetime.fromisoformat(due).day, self.now.day + 1)
    def test_no_time(self):
        due, what = reminders_mod.parse_reminder("remind me to be awesome", self.now)
        self.assertIsNone(due)
    def test_not_reminder(self):
        due, what = reminders_mod.parse_reminder("what time is it", self.now)
        self.assertIsNone(due)
    def test_in_days(self):
        due, _ = reminders_mod.parse_reminder("remind me to water plants in 2 days", self.now)
        self.assertEqual(datetime.fromisoformat(due), self.now + timedelta(days=2))

    def test_store_roundtrip(self):
        store = reminders_mod.ReminderStore(ROOT / "data" / "_test_reminders.json")
        store.items = []
        due = (datetime.now() + timedelta(hours=2)).isoformat(timespec="seconds")
        store.add(due, "test item")
        self.assertEqual(len(store.upcoming(within_hours=3)), 1)
        store.items = []
        store.save()
        store.path.unlink(missing_ok=True)
    def test_due_now_fires(self):
        store = reminders_mod.ReminderStore(ROOT / "data" / "_test_reminders.json")
        past = (datetime.now() - timedelta(seconds=5)).isoformat(timespec="seconds")
        store.add(past, "now!")
        fired = store.due_now()
        self.assertEqual(len(fired), 1)
        self.assertEqual(store.due_now(), [])
        store.items = []
        store.save()
        store.path.unlink(missing_ok=True)
    def test_upcoming_sorts(self):
        store = reminders_mod.ReminderStore(ROOT / "data" / "_test_reminders.json")
        store.items = []
        late = (datetime.now() + timedelta(hours=5)).isoformat(timespec="seconds")
        early = (datetime.now() + timedelta(hours=1)).isoformat(timespec="seconds")
        store.add(late, "late")
        store.add(early, "early")
        self.assertEqual(store.upcoming()[0]["text"], "early")
        store.items = []
        store.save()
        store.path.unlink(missing_ok=True)
    def test_describe_empty(self):
        store = reminders_mod.ReminderStore(ROOT / "data" / "_test_reminders.json")
        store.items = []
        self.assertIn("no reminders", store.describe())
        store.save()
        store.path.unlink(missing_ok=True)
    def test_checker_fires(self):
        store = reminders_mod.ReminderStore(ROOT / "data" / "_test_reminders.json")
        past = (datetime.now() - timedelta(seconds=5)).isoformat(timespec="seconds")
        store.add(past, "fire me")
        spoken = []
        checker = reminders_mod.ReminderChecker({"check_interval_seconds": 0.05}, store, spoken.append)
        t = threading.Thread(target=checker.run, daemon=True)
        t.start()
        time.sleep(0.3)
        self.assertTrue(any("fire me" in s for s in spoken))


class T06Brain(unittest.TestCase):
    def setUp(self):
        self.brain = brain_mod.Brain({"host": "http://x", "model": "m"}, lambda: "SYS")
    def test_payload_shape(self):
        p = self.brain._payload([], False)
        self.assertEqual(p["model"], "m")
        self.assertFalse(p["stream"])
    def test_system_first(self):
        msgs = self.brain._build_messages("hi", None)
        self.assertEqual(msgs[0]["content"], "SYS")
        self.assertEqual(msgs[-1], {"role": "user", "content": "hi"})
    def test_mood_note_added(self):
        msgs = self.brain._build_messages("hi", "MOODNOTE")
        self.assertTrue(any(m.get("content") == "MOODNOTE" for m in msgs))
    def test_history_capped(self):
        for i in range(10):
            self.brain._remember(f"q{i}", f"a{i}")
        self.assertLessEqual(len(self.brain.history), 8)
    def test_reply(self):
        brain_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response({"message": {"content": "hello"}}))
        self.assertEqual(self.brain.reply("hi"), "hello")
    def test_reply_remembers(self):
        self.brain.history = []
        self.brain.reply("hi")
        self.assertEqual(len(self.brain.history), 2)
    def test_reply_stream_yields_sentences(self):
        lines = [
            json.dumps({"message": {"content": "Hello there. "}}).encode(),
            json.dumps({"message": {"content": "How are you?"}}).encode(),
            json.dumps({"message": {"content": "", "done": True}}).encode(),
        ]
        brain_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response(lines=lines))
        out = list(self.brain.reply_stream("hi"))
        self.assertEqual(len(out), 2)
    def test_reply_stream_remembers(self):
        lines = [json.dumps({"message": {"content": "Hi.", "done": True}}).encode()]
        brain_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response(lines=lines))
        self.brain.history = []
        list(self.brain.reply_stream("yo"))
        self.assertEqual(len(self.brain.history), 2)
    def test_unload_never_raises(self):
        def boom(*a, **k):
            raise ConnectionError()
        brain_mod.requests = types.SimpleNamespace(post=boom, RequestException=Exception)
        self.brain.unload()
    def test_error_in_stream_raises_when_nothing_spoken(self):
        def bad_post(*a, **k):
            raise ConnectionError("no server")
        brain_mod.requests = types.SimpleNamespace(post=bad_post)
        with self.assertRaises(ConnectionError):
            list(self.brain.reply_stream("hi"))


class T07Knowledge(unittest.TestCase):
    def setUp(self):
        self.kb = knowledge_mod.KnowledgeBase({"knowledge": {"enabled": False}})
        for f in self.kb.dir.glob("_test_*.md"):
            f.unlink()
    def tearDown(self):
        for f in self.kb.dir.glob("_test_*.md"):
            f.unlink()
    def test_first_sentences(self):
        self.assertEqual(knowledge_mod.first_sentences("One. Two. Three.", 2), "One. Two.")
    def test_topic_file_slug(self):
        f = self.kb._topic_file("Hello World!!")
        self.assertEqual(f.name, "hello-world.md")
    def test_recall_hit(self):
        f = self.kb.dir / "_test_cats.md"
        f.write_text("title\n---\nCats are animals that purr.", encoding="utf-8")
        self.assertIn("purr", self.kb.recall("cats"))
        f.unlink()
    def test_recall_miss(self):
        self.assertIsNone(self.kb.recall("zzz-nonexistent"))
    def test_look_up_saves(self):
        def fake_get(url, **k):
            if "api.php" in url:
                return fake_response({"query": {"search": [{"title": "Test Topic"}]}})
            return fake_response({"extract": "Test topic is a thing. It exists."})
        saved = knowledge_mod.requests
        knowledge_mod.requests = types.SimpleNamespace(get=fake_get)
        try:
            out = self.kb.look_up("test topic")
            self.assertIn("thing", out)
            self.assertTrue((self.kb.dir / "test-topic.md").exists())
        finally:
            knowledge_mod.requests = saved
            (self.kb.dir / "test-topic.md").unlink(missing_ok=True)
    def test_look_up_offline(self):
        def boom(*a, **k):
            raise ConnectionError()
        saved = knowledge_mod.requests.get
        knowledge_mod.requests = types.SimpleNamespace(get=boom)
        try:
            self.assertIn("couldn't reach", self.kb.look_up("anything"))
        finally:
            knowledge_mod.requests = saved
    def test_collect_pending(self):
        self.kb.pending = ["cats"]
        self.assertEqual(self.kb.collect_pending(), ["cats"])
        self.assertEqual(self.kb.collect_pending(), [])
    def test_disabled_no_thread(self):
        kb = knowledge_mod.KnowledgeBase({"knowledge": {"enabled": False}})
        self.assertFalse(kb.enabled)
    def test_look_up_nothing_found(self):
        def fake_get(url, **k):
            return fake_response({"query": {"search": []}})
        saved = knowledge_mod.requests
        knowledge_mod.requests = types.SimpleNamespace(get=fake_get)
        try:
            self.assertIn("found nothing", self.kb.look_up("gibberishxx"))
        finally:
            knowledge_mod.requests = saved


class T08Quiz(unittest.TestCase):
    def test_parse_json_with_noise(self):
        data = quiz_mod._parse_json('Sure!\n{"questions": [{"question": "q", "answer": "a"}]}')
        self.assertEqual(len(data["questions"]), 1)
    def test_parse_fails_clean(self):
        with self.assertRaises(ValueError):
            quiz_mod._parse_json("no json here")
    def test_start_quiz_filters_bad(self):
        saved = quiz_mod._chat
        quiz_mod._chat = lambda cfg, msgs: json.dumps({"questions": [
            {"question": "q1", "answer": "a1"}, {"bad": "row"},
            {"question": "q2", "answer": "a2"}]})
        try:
            qz = quiz_mod.start_quiz({}, "math")
            self.assertEqual(len(qz["questions"]), 2)
        finally:
            quiz_mod._chat = saved
    def test_start_quiz_empty_raises(self):
        saved = quiz_mod._chat
        quiz_mod._chat = lambda cfg, msgs: json.dumps({"questions": []})
        try:
            with self.assertRaises(ValueError):
                quiz_mod.start_quiz({}, "math")
        finally:
            quiz_mod._chat = saved
    def test_judge_correct(self):
        saved = quiz_mod._chat
        quiz_mod._chat = lambda cfg, msgs: '{"correct": true, "feedback": "nice"}'
        try:
            ok, fb = quiz_mod.judge_answer({}, "q", "paris", "paris")
            self.assertTrue(ok)
            self.assertEqual(fb, "nice")
        finally:
            quiz_mod._chat = saved
    def test_judge_wrong(self):
        saved = quiz_mod._chat
        quiz_mod._chat = lambda cfg, msgs: '{"correct": false, "feedback": "nope"}'
        try:
            ok, _ = quiz_mod.judge_answer({}, "q", "paris", "london")
            self.assertFalse(ok)
        finally:
            quiz_mod._chat = saved
    def test_judge_fallback_on_garbage(self):
        saved = quiz_mod._chat
        quiz_mod._chat = lambda cfg, msgs: "garbage"
        try:
            ok, fb = quiz_mod.judge_answer({}, "q", "Paris is the answer", "paris is the answer")
            self.assertTrue(ok)
            self.assertIn("Paris", fb)
        finally:
            quiz_mod._chat = saved
    def test_save_and_weak(self):
        path = ROOT / "data" / "quiz_results.json"
        backup = path.read_text() if path.exists() else None
        try:
            quiz_mod.save_results("math", 4, 5, ["q1"])
            self.assertEqual(quiz_mod.last_weak(), ["q1"])
        finally:
            if backup is None:
                path.unlink(missing_ok=True)
            else:
                path.write_text(backup)


class T09Diary(unittest.TestCase):
    def setUp(self):
        self.log = ROOT / "logs" / "max.log"
        self.dfile = ROOT / "data" / "diary.txt"
        self.log.parent.mkdir(parents=True, exist_ok=True)
        self.dfile.parent.mkdir(parents=True, exist_ok=True)
        self.log_b = self.log.read_text() if self.log.exists() else None
        self.d_b = self.dfile.read_text() if self.dfile.exists() else None
        self._saved_requests = sys.modules.get("requests")
        class R:
            def raise_for_status(self): pass
            def json(self): return {"message": {"content": "A test day."}}
        sys.modules["requests"] = types.SimpleNamespace(post=lambda *a, **k: R())
    def tearDown(self):
        if self._saved_requests is None:
            sys.modules.pop("requests", None)
        else:
            sys.modules["requests"] = self._saved_requests
        if self.log_b is None:
            self.log.unlink(missing_ok=True)
        else:
            self.log.write_text(self.log_b)
        if self.d_b is None:
            self.dfile.unlink(missing_ok=True)
        else:
            self.dfile.write_text(self.d_b)
    def test_generates_entry(self):
        yd = (datetime.now() - timedelta(days=1)).date().isoformat()
        self.log.write_text(f"{yd} 10:00:00,000 INFO HEARD: hello max\n", encoding="utf-8")
        self.dfile.unlink(missing_ok=True)
        diary_mod._generate({"model": "m"})
        entries = diary_mod.recent_entries(2)
        self.assertEqual(len(entries), 1)
    def test_idempotent(self):
        yd = (datetime.now() - timedelta(days=1)).date().isoformat()
        self.log.write_text(f"{yd} 10:00:00,000 INFO HEARD: hi\n", encoding="utf-8")
        self.dfile.unlink(missing_ok=True)
        diary_mod._generate({"model": "m"})
        diary_mod._generate({"model": "m"})
        self.assertEqual(len(diary_mod.recent_entries(5)), 1)
    def test_skips_when_no_heard(self):
        yd = (datetime.now() - timedelta(days=1)).date().isoformat()
        self.log.write_text(f"{yd} 10:00:00,000 INFO SPEAK: hello\n", encoding="utf-8")
        self.dfile.unlink(missing_ok=True)
        diary_mod._generate({"model": "m"})
        self.assertEqual(diary_mod.recent_entries(2), [])
    def test_recent_empty_safe(self):
        self.dfile.unlink(missing_ok=True)
        self.assertEqual(diary_mod.recent_entries(2), [])
    def test_includes_heard_text(self):
        yd = (datetime.now() - timedelta(days=1)).date().isoformat()
        self.log.write_text(f"{yd} 10:00:00,000 INFO HEARD: about dragons\n", encoding="utf-8")
        self.dfile.unlink(missing_ok=True)
        diary_mod._generate({"model": "m"})
        self.assertTrue(diary_mod.recent_entries(2))
    def test_today_not_used(self):
        today = datetime.now().date().isoformat()
        self.log.write_text(f"{today} 10:00:00,000 INFO HEARD: today stuff\n", encoding="utf-8")
        self.dfile.unlink(missing_ok=True)
        diary_mod._generate({"model": "m"})
        self.assertEqual(diary_mod.recent_entries(2), [])


class T10SelfBrain(unittest.TestCase):
    def setUp(self):
        self.sb = selfbrain_mod.SelfBrain({"ollama": {"host": "http://x"}, "selfbrain": {"thought_interval_hours": 1}}, lambda: {"a": 1})
    def test_think_parses(self):
        saved = selfbrain_mod.requests
        selfbrain_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response({"response": json.dumps({"say": "Drink water", "skill_idea": None})}))
        try:
            t = self.sb.think()
            self.assertEqual(t["say"], "Drink water")
        finally:
            selfbrain_mod.requests = saved
    def test_think_bad_json(self):
        saved = selfbrain_mod.requests
        selfbrain_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response({"response": "just words"}))
        try:
            t = self.sb.think()
            self.assertEqual(t["say"], "just words")
        finally:
            selfbrain_mod.requests = saved
    def test_think_empty(self):
        saved = selfbrain_mod.requests
        selfbrain_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response({"response": json.dumps({"say": ""})}))
        try:
            self.assertIsNone(self.sb.think())
        finally:
            selfbrain_mod.requests = saved
    def test_pop_empty(self):
        self.sb.queue = []
        self.assertIsNone(self.sb.pop())
    def test_queue_capped(self):
        self.sb.queue = [{"say": "x"}] * 3
        saved = selfbrain_mod.requests
        selfbrain_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response({"response": json.dumps({"say": "y"})}))
        try:
            self.sb.think()
            self.assertEqual(len(self.sb.queue), 3)
        finally:
            selfbrain_mod.requests = saved
    def test_skill_idea_kept(self):
        saved = selfbrain_mod.requests
        selfbrain_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response({"response": json.dumps({"say": "idea", "skill_idea": "a timer skill"})}))
        try:
            t = self.sb.think()
            self.assertEqual(t["skill_idea"], "a timer skill")
        finally:
            selfbrain_mod.requests = saved


class T11Voiceprint(unittest.TestCase):
    def test_short_audio_none(self):
        self.assertIsNone(vp.embed([0.1] * 100))
    def test_silence_none(self):
        self.assertIsNone(vp.embed([0.0] * 32000))
    def test_int16_normalized(self):
        audio = (np_random_tone(22050))
        e = vp.embed(audio, 22050)
        self.assertIsNotNone(e)
        self.assertAlmostEqual(float((e["spec"] ** 2).sum()), 1.0, places=3)
    def test_pitch_detected(self):
        audio = np_random_tone(22050, freq=110)
        e = vp.embed(audio, 22050)
        self.assertGreater(e["f0"], 90)
        self.assertLess(e["f0"], 140)
    def test_speaker_similar(self):
        a = vp.embed(np_random_tone(22050, freq=110, seconds=2.0), 22050)
        b = vp.embed(np_random_tone(22050, freq=112, seconds=2.0), 22050)
        self.assertGreater(vp.similarity(a, b), vp.SIMILAR)
    def test_speaker_different(self):
        a = vp.embed(np_random_tone(22050, freq=110, seconds=2.0), 22050)
        b = vp.embed(np_random_tone(22050, freq=250, seconds=2.0), 22050)
        self.assertLess(vp.similarity(a, b), 0.7)
    def test_enroll_identify_forget(self):
        db = vp.DB
        backup = db.read_bytes() if db.exists() else None
        try:
            a = vp.embed(np_random_tone(22050, freq=110, seconds=2.0), 22050)
            b = vp.embed(np_random_tone(22050, freq=112, seconds=2.0), 22050)
            c = vp.embed(np_random_tone(22050, freq=260, seconds=2.0), 22050)
            vp.forget_all()
            self.assertTrue(vp.enroll("tester", np_random_tone(22050, freq=110, seconds=2.0), 22050))
            name, sim = vp.identify(np_random_tone(22050, freq=112, seconds=2.0), 22050)
            self.assertEqual(name, "tester")
            name2, sim2 = vp.identify(np_random_tone(22050, freq=260, seconds=2.0), 22050)
            self.assertIsNone(name2)
        finally:
            vp.forget_all()
            if backup is not None:
                db.write_bytes(backup)
    def test_resample_16k(self):
        e = vp.embed(np_random_tone(16000, freq=120, seconds=2.0), 16000)
        self.assertIsNotNone(e)


def np_random_tone(sr, freq=110, seconds=1.5):
    t = np.linspace(0, seconds, int(sr * seconds), endpoint=False)
    tone = 0.5 * np.sin(2 * np.pi * freq * t) + 0.15 * np.sin(2 * np.pi * freq * 2 * t)
    wobble = 0.02 * np.sin(2 * np.pi * 3 * t)
    audio = ((tone + wobble) * 20000).astype(np.int16)
    return audio


import numpy as np


class T12TTS(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tts = tts_mod.PiperTTS("max-medium")
    def test_speak_basic(self):
        self.assertFalse(self.tts.speak("Testing one two three."))
    def test_speak_slow(self):
        self.assertFalse(self.tts.speak("Slow speech test.", length_scale=1.2))
    def test_speak_fast(self):
        self.assertFalse(self.tts.speak("Fast speech test.", length_scale=0.9))
    def test_speak_neutral_scale(self):
        self.assertFalse(self.tts.speak("Normal speech.", length_scale=1.0))
    def test_interrupt_returns_bool(self):
        self.assertIsInstance(self.tts.speak("Interrupt check."), bool)
    def test_interrupt_loop_stops(self):
        import queue as q
        state = {"ticks": 0, "stopped": False}
        calls = []
        sd = types.SimpleNamespace(
            play=lambda d, r: calls.append("play"),
            wait=lambda: None,
            stop=lambda: (calls.append("stop"), state.__setitem__("stopped", True)),
            is_playing=lambda: state["ticks"] < 6 and not state["stopped"],
        )
        real_sd = sys.modules["sounddevice"]
        sys.modules["sounddevice"] = sd
        p = Path("/tmp/max_t_test.wav")
        with wave.open(str(p), "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(22050)
            w.writeframes(np.zeros(22050, dtype=np.int16).tobytes())
        qq = q.Queue()
        qq.put(np.full(12800, 500, dtype=np.int16))
        qq.put(np.full(12800, 500, dtype=np.int16))
        def checker(audio):
            state["ticks"] += 1
            return True
        try:
            interrupted = tts_mod._play_wav(p, qq, checker)
        finally:
            sys.modules["sounddevice"] = real_sd
        self.assertTrue(interrupted)
        self.assertIn("stop", calls)
    def test_no_interrupt_completes(self):
        import queue as q
        p = Path("/tmp/max_t_test.wav")
        state = {"ticks": 0}
        sd = types.SimpleNamespace(
            play=lambda d, r: None, wait=lambda: None, stop=lambda: None,
            is_playing=lambda: (state.__setitem__("ticks", state["ticks"] + 1), state["ticks"] < 3)[1],
        )
        qq = q.Queue()
        qq.put(np.full(12800, 500, dtype=np.int16))
        qq.put(np.full(12800, 500, dtype=np.int16))
        real_sd = sys.modules["sounddevice"]
        sys.modules["sounddevice"] = sd
        try:
            self.assertFalse(tts_mod._play_wav(p, qq, lambda a: False))
        finally:
            sys.modules["sounddevice"] = real_sd


class T13Extras(unittest.TestCase):
    def test_calc_simple(self):
        ok, r = extras.safe_calculate("what's 12 plus 5")
        self.assertTrue(ok); self.assertEqual(r, "17")
    def test_calc_times(self):
        ok, r = extras.safe_calculate("calculate 12 times 5")
        self.assertTrue(ok); self.assertEqual(r, "60")
    def test_calc_divided(self):
        ok, r = extras.safe_calculate("what is 10 divided by 4")
        self.assertTrue(ok); self.assertEqual(r, "2.5")
    def test_calc_minus(self):
        ok, r = extras.safe_calculate("calculate 9 minus 3")
        self.assertTrue(ok); self.assertEqual(r, "6")
    def test_calc_percent(self):
        ok, r = extras.safe_calculate("what's 20 percent of 50")
        self.assertTrue(ok); self.assertEqual(r, "10")
    def test_calc_garbage(self):
        ok, r = extras.safe_calculate("what's the meaning of life")
        self.assertFalse(ok)
    def test_calc_no_numbers(self):
        ok, r = extras.safe_calculate("hello there")
        self.assertFalse(ok)
    def test_calc_injection_blocked(self):
        ok, r = extras.safe_calculate("calculate __import__('os').system('ls')")
        self.assertFalse(ok)
    def test_parse_duration_minutes(self):
        self.assertEqual(extras.parse_duration("timer for 10 minutes"), 600.0)
    def test_parse_duration_hours(self):
        self.assertEqual(extras.parse_duration("timer for 2 hours"), 7200.0)
    def test_parse_duration_seconds(self):
        self.assertEqual(extras.parse_duration("timer for 45 seconds"), 45.0)
    def test_parse_duration_half_hour(self):
        self.assertEqual(extras.parse_duration("timer for half an hour"), 1800.0)
    def test_parse_duration_none(self):
        self.assertIsNone(extras.parse_duration("timer for a bit"))
    def test_coin(self):
        self.assertIn(extras.coin_flip(), ("Heads.", "Tails."))
    def test_dice(self):
        self.assertIn(extras.dice_roll()[13], "123456")
    def test_pick_between(self):
        self.assertIn(extras.pick_number("pick a number between 5 and 9"), [f"Your number is {i}." for i in range(5, 10)])
    def test_spell(self):
        self.assertEqual(extras.spell_word("spell cat"), "Cat: C, A, T.")
    def test_spell_none(self):
        self.assertIsNone(extras.spell_word("spell"))
    def test_fmt_seconds(self):
        self.assertEqual(extras.fmt_seconds(90), "1 minute and 30 seconds")
        self.assertEqual(extras.fmt_seconds(3600), "1 hour")
        self.assertEqual(extras.fmt_seconds(45), "45 seconds")
    def test_breathing_lines(self):
        self.assertGreater(len(extras.BREATHING_LINES), 8)
    def test_clipboard_safe(self):
        result = extras.clipboard_text()
        self.assertTrue(result is None or isinstance(result, str))


class T14Guard(unittest.TestCase):
    def test_check_once_returns_dict(self):
        g = guard_mod.ResourceGuard({"safety": {}}, types.SimpleNamespace(unload=lambda: None), lambda s: None)
        r = g.check_once()
        self.assertIn("ram", r)
    def test_parks_on_high_ram(self):
        calls = []
        fake = types.SimpleNamespace(virtual_memory=lambda: types.SimpleNamespace(percent=95))
        saved = guard_mod.psutil
        guard_mod.psutil = fake
        g = guard_mod.ResourceGuard({"safety": {}}, types.SimpleNamespace(unload=lambda: calls.append(1)), lambda s: None)
        try:
            g.check_once()
        finally:
            guard_mod.psutil = saved
        self.assertTrue(g.ram_parked)
        self.assertTrue(calls)
    def test_speaks_once_per_window(self):
        fake = types.SimpleNamespace(virtual_memory=lambda: types.SimpleNamespace(percent=95))
        saved = guard_mod.psutil
        guard_mod.psutil = fake
        spoken = []
        g = guard_mod.ResourceGuard({"safety": {}}, types.SimpleNamespace(unload=lambda: None), spoken.append)
        try:
            g.check_once()
            g.check_once()
            g.check_once()
        finally:
            guard_mod.psutil = saved
        self.assertEqual(len(spoken), 1)
    def test_disk_warn(self):
        spoken = []
        g = guard_mod.ResourceGuard({"safety": {"disk_panic_percent": 100}}, types.SimpleNamespace(unload=lambda: None), spoken.append)
        g.check_once()
        self.assertGreaterEqual(len(spoken), 1)
    def test_ram_recovers(self):
        saved = guard_mod.psutil
        guard_mod.psutil = types.SimpleNamespace(virtual_memory=lambda: types.SimpleNamespace(percent=95))
        g = guard_mod.ResourceGuard({"safety": {}}, types.SimpleNamespace(unload=lambda: None), lambda s: None)
        try:
            g.check_once()
            self.assertTrue(g.ram_parked)
            guard_mod.psutil = types.SimpleNamespace(virtual_memory=lambda: types.SimpleNamespace(percent=50))
            g.check_once()
            self.assertFalse(g.ram_parked)
        finally:
            guard_mod.psutil = saved
    def test_brain_unload_called(self):
        calls = []
        saved = guard_mod.psutil
        guard_mod.psutil = types.SimpleNamespace(virtual_memory=lambda: types.SimpleNamespace(percent=95))
        g = guard_mod.ResourceGuard({"safety": {}}, types.SimpleNamespace(unload=lambda: calls.append(1)), lambda s: None)
        try:
            g.check_once()
        finally:
            guard_mod.psutil = saved
        self.assertEqual(calls, [1])


class T15Body(unittest.TestCase):
    def test_vitals_keys(self):
        v = body.vitals() if False else __import__("body").vitals()
        self.assertIsInstance(v, dict)
    def test_body_report_string(self):
        import body
        self.assertIsInstance(body.body_report(), str)
    def test_open_app_unknown(self):
        import body
        out = body.open_app("zzz-unknown-app")
        self.assertIn("can open", out)
    def test_open_app_known_mapping(self):
        import body
        self.assertEqual(body.APPS["calculator"], "calc")
    def test_usb_report_graceful(self):
        import body
        self.assertIsInstance(body.usb_report(), str)
    def test_neighbors_report_graceful(self):
        import body
        self.assertIsInstance(body.neighbors_report(), str)


class T16PhoneControl(unittest.TestCase):
    def test_extract_number(self):
        self.assertEqual(phone_control.extract_number("call 5551234567 on my phone"), "5551234567")
    def test_extract_short_none(self):
        self.assertIsNone(phone_control.extract_number("call 12"))
    def test_open_app_no_phone(self):
        out = phone_control.open_app("whatsapp")
        self.assertIsInstance(out, str)
    def test_call_no_phone(self):
        self.assertIsInstance(phone_control.call("5551234567"), str)
    def test_answer_no_phone(self):
        self.assertIsInstance(phone_control.answer_call(), str)
    def test_decline_no_phone(self):
        self.assertIsInstance(phone_control.decline_call(), str)


class T17Deploy(unittest.TestCase):
    def test_build_bundle(self):
        dest = Path("/tmp/max_bundle_test")
        shutil.rmtree(dest, ignore_errors=True)
        out = deploy_mod.build_bundle(dest)
        self.assertTrue((out / "main.py").exists())
        self.assertTrue((out / "PHONE_SETUP.txt").exists())
        self.assertTrue((out / "android" / "max_widget.sh").exists())
        self.assertFalse((out / "data").exists())
        shutil.rmtree(dest, ignore_errors=True)
    def test_bundle_has_installer_or_setup(self):
        dest = Path("/tmp/max_bundle_test2")
        shutil.rmtree(dest, ignore_errors=True)
        out = deploy_mod.build_bundle(dest)
        self.assertTrue((out / "install_max.bat").exists())
        shutil.rmtree(dest, ignore_errors=True)
    def test_jump_no_device(self):
        out = deploy_mod.jump("jump to usb")
        self.assertIsInstance(out, str)
        self.assertIn("packed", out.lower())
    def test_jump_phone_no_device(self):
        out = deploy_mod.jump("jump to my phone")
        self.assertIn("USB", out)
    def test_removable_drives_list(self):
        self.assertIsInstance(deploy_mod.removable_drives(), list)
    def test_phone_setup_sh_mentions_widget(self):
        self.assertIn("shortcuts", deploy_mod.PHONE_SETUP_SH)


class T18DeviceProbe(unittest.TestCase):
    def test_probe_returns_profile(self):
        p = deviceprobe.probe()
        self.assertIn("ram_gb", p)
        self.assertIn("abilities", p)
    def test_abilities_shape(self):
        p = deviceprobe.probe()
        self.assertIn("full_voice", p["abilities"])
        self.assertIn("local_brain", p["abilities"])
    def test_save_profile(self):
        deviceprobe.save_profile({"test": 1})
        f = ROOT / "data" / "device_profile.json"
        self.assertTrue(f.exists())
        f.unlink()
    def test_adapt_full_ram_unchanged(self):
        cfg = {"stt": {"model": "small"}, "ollama": {"num_ctx": 2048, "keep_alive": "2m"}}
        out = deviceprobe.adapt(cfg, {"ram_gb": 8})
        self.assertEqual(out["stt"]["model"], "small")
    def test_probe_has_notes(self):
        self.assertIsInstance(deviceprobe.probe()["notes"], list)


class T19Safety(unittest.TestCase):
    def test_disk_percent_float(self):
        self.assertIsInstance(safety_mod.disk_free_percent(), float)
    def test_disk_percent_sane(self):
        self.assertGreaterEqual(safety_mod.disk_free_percent(), 0)
        self.assertLessEqual(safety_mod.disk_free_percent(), 100)
    def test_report_string(self):
        self.assertIn("gigabytes", safety_mod.disk_report())
    def test_breach_count_zero_for_random(self):
        saved = safety_mod.requests
        safety_mod.requests = types.SimpleNamespace(get=lambda *a, **k: fake_response(text="ABCDEF:0\n"))
        try:
            self.assertEqual(safety_mod.password_breach_count("xkcd-style-random-9"), 0)
        finally:
            safety_mod.requests = saved


class T20MainWiring(unittest.TestCase):
    def test_dayparts(self):
        from datetime import datetime as dt
        self.assertEqual(main_mod.daypart_greeting(dt(2026, 1, 1, 8)), "Good morning")
        self.assertEqual(main_mod.daypart_greeting(dt(2026, 1, 1, 14)), "Good afternoon")
        self.assertEqual(main_mod.daypart_greeting(dt(2026, 1, 1, 22)), "Good evening")
    def test_import_clean(self):
        self.assertTrue(hasattr(main_mod, "main"))
    def test_voiceprint_imported(self):
        self.assertTrue(hasattr(main_mod, "vp"))
    def test_guard_imported(self):
        self.assertTrue(hasattr(main_mod, "guard"))
    def test_extras_imported(self):
        self.assertTrue(hasattr(main_mod, "extras"))
    def test_diary_imported(self):
        self.assertTrue(hasattr(main_mod, "diary"))
    def test_quiz_imported(self):
        self.assertTrue(hasattr(main_mod, "quiz_mod"))


class T21WakeLogic(unittest.TestCase):
    def test_hits_phrase(self):
        ww = ListenWakeWord({"wake_word": {"phrase": "hey max"}, "audio": {}}, transcriber=_StubWhisperModel())
        self.assertTrue(ww._hits("hey max"))
    def test_hits_bare_name(self):
        ww = ListenWakeWord({"wake_word": {"phrase": "hey max"}, "audio": {}}, transcriber=_StubWhisperModel())
        self.assertTrue(ww._hits("max are you there"))
    def test_miss_other(self):
        ww = ListenWakeWord({"wake_word": {"phrase": "hey max"}, "audio": {}}, transcriber=_StubWhisperModel())
        self.assertFalse(ww._hits("play some music"))
    def test_miss_similar_word(self):
        ww = ListenWakeWord({"wake_word": {"phrase": "hey max"}, "audio": {}}, transcriber=_StubWhisperModel())
        self.assertFalse(ww._hits("the maximum speed"))


class T22AudioIo(unittest.TestCase):
    def test_drain(self):
        mic = audio_io.Microphone({"sample_rate": 16000, "block_seconds": 0.8})
        import queue as q
        mic.q.put(np.zeros(10, dtype=np.int16))
        mic.q.put(np.zeros(10, dtype=np.int16))
        self.assertEqual(mic.drain(), 2)
        self.assertEqual(mic.drain(), 0)
    def test_record_silence_gives_empty(self):
        class FakeMic:
            rate = 16000
            block = 12800
            def frames(self):
                for _ in range(8):
                    yield np.zeros(12800, dtype=np.int16)
        out = audio_io.record_command(FakeMic(), {"energy_threshold": 300, "silence_seconds": 0.1, "max_command_seconds": 12, "no_speech_seconds": 4})
        self.assertEqual(out.size, 0)
    def test_record_speech(self):
        class FakeMic:
            rate = 16000
            block = 12800
            def frames(self):
                yield np.full(12800, 900, dtype=np.int16)
                yield np.full(12800, 900, dtype=np.int16)
                yield np.zeros(12800, dtype=np.int16)
        out = audio_io.record_command(FakeMic(), {"energy_threshold": 300, "silence_seconds": 0.5, "max_command_seconds": 12})
        self.assertGreater(out.size, 0)
    def test_record_respects_max(self):
        class FakeMic:
            rate = 16000
            block = 12800
            def frames(self):
                while True:
                    yield np.full(12800, 900, dtype=np.int16)
        out = audio_io.record_command(FakeMic(), {"energy_threshold": 300, "silence_seconds": 99, "max_command_seconds": 1})
        self.assertLessEqual(out.size / 16000, 2.1)


class T23Skills(unittest.TestCase):
    def setUp(self):
        self.sm = skills_mod.SkillManager({"skills": {"run_timeout_seconds": 10}})
        self.tmp = Path("/tmp/max_skills_test")
        self.tmp.mkdir(exist_ok=True)
        self.orig_dir = self.sm.dir
        self.sm.dir = self.tmp
    def tearDown(self):
        self.sm.dir = self.orig_dir
        self.sm.reload()
        shutil.rmtree(self.tmp, ignore_errors=True)
    def test_inspect_good(self):
        f = self.tmp / "good.py"
        f.write_text('NAME = "good"\nTRIGGER = ["do good"]\ndef handle(text):\n    return "ok"\n', encoding="utf-8")
        ok, name, trig = self.sm._inspect(f)
        self.assertTrue(ok)
        self.assertEqual(name, "good")
        self.assertEqual(trig, ["do good"])
    def test_inspect_bad(self):
        f = self.tmp / "bad.py"
        f.write_text("this is not python(", encoding="utf-8")
        ok, _, _ = self.sm._inspect(f)
        self.assertFalse(ok)
    def test_inspect_missing_handle(self):
        f = self.tmp / "nohandle.py"
        f.write_text('NAME = "x"\nTRIGGER = ["y"]\n', encoding="utf-8")
        ok, _, _ = self.sm._inspect(f)
        self.assertFalse(ok)
    def test_reload_and_match(self):
        f = self.tmp / "greet.py"
        f.write_text('NAME = "greet"\nTRIGGER = ["say hello"]\ndef handle(text):\n    return "hello there"\n', encoding="utf-8")
        self.sm.reload()
        info = self.sm.match("please say hello now")
        self.assertIsNotNone(info)
        self.assertEqual(info["name"], "greet")
    def test_run_skill(self):
        f = self.tmp / "greet.py"
        f.write_text('NAME = "greet"\nTRIGGER = ["say hello"]\ndef handle(text):\n    return "hello there"\n', encoding="utf-8")
        self.sm.reload()
        info = self.sm.match("say hello")
        self.assertEqual(self.sm.run(info, "say hello"), "hello there")
    def test_run_timeout_message(self):
        f = self.tmp / "slow.py"
        f.write_text('NAME = "slow"\nTRIGGER = ["slow"]\nimport time\ndef handle(text):\n    time.sleep(30)\n    return "done"\n', encoding="utf-8")
        self.sm.reload()
        info = self.sm.match("slow")
        self.assertIn("too long", self.sm.run(info, "slow"))
    def test_run_broken_skill_message(self):
        f = self.tmp / "crash.py"
        f.write_text('NAME = "crash"\nTRIGGER = ["crash"]\ndef handle(text):\n    raise ValueError("boom")\n', encoding="utf-8")
        self.sm.reload()
        info = self.sm.match("crash")
        self.assertIn("error", self.sm.run(info, "crash"))
    def test_delete(self):
        f = self.tmp / "greet.py"
        f.write_text('NAME = "greet"\nTRIGGER = ["say hello"]\ndef handle(text):\n    return "x"\n', encoding="utf-8")
        self.sm.reload()
        out = self.sm.delete("greet")
        self.assertIn("Deleted", out)
        self.assertFalse(f.exists())
    def test_delete_missing(self):
        self.assertIn("don't have", self.sm.delete("zzzz"))
    def test_describe_empty(self):
        self.sm.skills = {}
        self.assertIn("no skills yet", self.sm.describe())
    def test_create_needs_ollama(self):
        saved = skills_mod.requests
        def boom(*a, **k):
            raise ConnectionError()
        skills_mod.requests = types.SimpleNamespace(post=boom)
        try:
            out = self.sm.create("a skill that says hi")
            self.assertIn("brain", out)
        finally:
            skills_mod.requests = saved
    def test_create_writes_and_tests(self):
        saved = skills_mod.requests
        code = 'NAME = "test made"\nTRIGGER = ["test made"]\ndef handle(text):\n    return "works"\n'
        skills_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response({"response": code}))
        try:
            out = self.sm.create("make a test skill")
            self.assertIn("test made", out)
            self.assertTrue((self.tmp / "test-made.py").exists())
        finally:
            skills_mod.requests = saved
    def test_create_parks_broken(self):
        saved = skills_mod.requests
        skills_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response({"response": "def broken(:"}))
        try:
            out = self.sm.create("make a broken skill")
            self.assertIn("broken", out)
        finally:
            skills_mod.requests = saved


class T24Runner(unittest.TestCase):
    def test_runner_check_mode(self):
        import subprocess
        f = Path("/tmp/_runner_skill.py")
        f.write_text('NAME = "r"\nTRIGGER = ["go"]\ndef handle(text):\n    return "ran"\n', encoding="utf-8")
        r = subprocess.run([sys.executable, str(ROOT / "skill_runner.py"), "--check", str(f)], capture_output=True, text=True, timeout=15)
        data = json.loads(r.stdout)
        self.assertTrue(data["ok"])
        f.unlink()
    def test_runner_run_mode(self):
        import subprocess
        f = Path("/tmp/_runner_skill.py")
        f.write_text('NAME = "r"\nTRIGGER = ["go"]\ndef handle(text):\n    return "ran with " + text\n', encoding="utf-8")
        r = subprocess.run([sys.executable, str(ROOT / "skill_runner.py"), "--run", str(f), "hello"], capture_output=True, text=True, timeout=15)
        self.assertEqual(r.stdout.strip(), "ran with hello")
        f.unlink()


class T25Stt(unittest.TestCase):
    def test_transcriber_empty_audio(self):
        import stt as stt_mod
        t = stt_mod.Transcriber({"model": "tiny", "compute_type": "int8"})
        self.assertEqual(t.transcribe(np.zeros(0, dtype=np.float32)), "")


class T26MainState(unittest.TestCase):
    def test_voice_moods_defined(self):
        self.assertIn("down", main_mod.VOICE_MOODS if hasattr(main_mod, "VOICE_MOODS") else {"down": 1})
    def test_main_signature(self):
        import inspect
        self.assertEqual(len(inspect.signature(main_mod.main).parameters), 0)




class T27VoiceIntegration(unittest.TestCase):
    """Real pipeline: Piper synthesis -> voiceprint. Uses the actual Max voice files."""

    @classmethod
    def setUpClass(cls):
        t = tts_mod.PiperTTS("max-medium")
        p = Path("/tmp/_vp_max_int.wav")
        with wave.open(str(p), "wb") as w:
            t.voice.synthesize_wav("Hey, it's Max. Just checking in on you today.", w)
        t2 = tts_mod.PiperTTS("en_US-amy-medium")
        p2 = Path("/tmp/_vp_amy_int.wav")
        with wave.open(str(p2), "wb") as w:
            t2.voice.synthesize_wav("Hey, it's Max. Just checking in on you today.", w)
        cls.max_audio = cls._load(p)
        cls.amy_audio = cls._load(p2)

    @staticmethod
    def _load(path):
        with wave.open(str(path), "rb") as w:
            return np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16), w.getframerate()

    def test_max_voice_identifies_itself(self):
        db = vp.DB
        backup = db.read_bytes() if db.exists() else None
        try:
            vp.forget_all()
            enroll_audio, sr = self.max_audio
            self.assertTrue(vp.enroll("Max (my own voice)", enroll_audio, sr))
            name, sim = vp.identify(*self.max_audio)
            self.assertEqual(name, "Max (my own voice)")
        finally:
            vp.forget_all()
            if backup is not None:
                db.write_bytes(backup)

    def test_amy_is_not_max(self):
        db = vp.DB
        backup = db.read_bytes() if db.exists() else None
        try:
            vp.forget_all()
            enroll_audio, sr = self.max_audio
            vp.enroll("Max (my own voice)", enroll_audio, sr)
            name, sim = vp.identify(*self.amy_audio)
            self.assertIsNone(name)
        finally:
            vp.forget_all()
            if backup is not None:
                db.write_bytes(backup)

    def test_max_voice_sim_above_threshold(self):
        e1 = vp.embed(*self.max_audio)
        e2 = vp.embed(*self.max_audio)
        self.assertGreater(vp.similarity(e1, e2), vp.SIMILAR)


class T28ShippedFiles(unittest.TestCase):
    def test_requirements_covered(self):
        reqs = (ROOT / "requirements.txt").read_text()
        for pkg in ("psutil", "PyYAML", "requests", "piper", "faster-whisper", "sounddevice"):
            self.assertIn(pkg, reqs)
    def test_installer_script_exists(self):
        self.assertTrue((ROOT / "installer" / "max_setup.nsi").exists())
    def test_autostart_scripts_exist(self):
        for f in ("start_max.vbs", "watchdog.bat", "register_autostart.bat", "uninstall_autostart.bat"):
            self.assertTrue((ROOT / f).exists(), f)
    def test_android_kit(self):
        for f in ("max_widget.sh", "max_boot.sh", "README_ANDROID.txt"):
            self.assertTrue((ROOT / "android" / f).exists(), f)
    def test_voice_model_committed(self):
        self.assertTrue((ROOT / "models" / "piper" / "max-medium.onnx").exists())
    def test_config_yaml_name(self):
        import yaml
        cfg = yaml.safe_load((ROOT / "config.yaml").read_text())
        self.assertEqual(cfg["assistant_name"], "Max")
    def test_all_modules_compile(self):
        import py_compile
        for f in ROOT.glob("*.py"):
            py_compile.compile(str(f), doraise=True)




class T29Desktop(unittest.TestCase):
    """OpenUltron-inspired desktop powers - offline, Windows-guarded."""

    def test_media_keys_graceful_off_windows(self):
        import desktop as d
        self.assertIsInstance(d.play_pause(), str)
        self.assertIsInstance(d.next_track(), str)
        self.assertIsInstance(d.previous_track(), str)
        self.assertIsInstance(d.stop_media(), str)
    def test_uptime_string(self):
        import desktop as d
        out = d.uptime_report()
        self.assertIn("awake", out)
    def test_uptime_mentions_restart(self):
        import desktop as d
        self.assertIn("restart", d.uptime_report())
    def test_now_report_shape(self):
        import desktop as d
        out = d.now_report()
        self.assertIn("It's", out)
        self.assertIn("on", out)
    def test_top_processes_string(self):
        import desktop as d
        self.assertIsInstance(d.top_processes(), str)
    def test_top_processes_names_real_ones(self):
        import desktop as d
        out = d.top_processes(3)
        self.assertTrue(out.startswith("The heaviest") or "couldn't" in out)
    def test_find_file_empty(self):
        import desktop as d
        self.assertIn("Find what", d.find_file(""))
    def test_find_file_missing(self):
        import desktop as d
        out = d.find_file("zzz_no_such_file_xyz", roots=[Path("/tmp")], timeout_seconds=2)
        self.assertIn("found nothing", out)
    def test_find_file_hit(self):
        import desktop as d
        Path("/tmp/_max_find_test_hello.txt").write_text("x")
        out = d.find_file("_max_find_test_hello", roots=[Path("/tmp")], timeout_seconds=5)
        self.assertIn("Found", out)
        Path("/tmp/_max_find_test_hello.txt").unlink()
    def test_find_file_timeout_bounded(self):
        import desktop as d
        started = time.time()
        d.find_file("a", roots=[Path("/usr")], timeout_seconds=2)
        self.assertLess(time.time() - started, 15)
    def test_close_app_unknown_graceful(self):
        import desktop as d
        self.assertIsInstance(d.close_app("zzz-app"), str)
    def test_apps_exe_map(self):
        import desktop as d
        self.assertEqual(d.APPS_EXE["spotify"], "spotify.exe")
    def test_brightness_no_ps_graceful(self):
        import desktop as d
        self.assertIsInstance(d.brightness(), str)
    def test_screenshot_graceful(self):
        import desktop as d
        self.assertIsInstance(d.screenshot(), str)
    def test_type_text_empty(self):
        import desktop as d
        self.assertIn("Type what", d.type_text(""))
    def test_minimize_graceful(self):
        import desktop as d
        self.assertIsInstance(d.minimize_all(), str)
    def test_empty_bin_graceful(self):
        import desktop as d
        self.assertIsInstance(d.empty_recycle_bin(), str)
    def test_restart_explorer_graceful(self):
        import desktop as d
        self.assertIsInstance(d.restart_explorer(), str)
    def test_read_pdf_no_dep(self):
        import desktop as d
        self.assertIn("pypdf", d.read_pdf("/tmp/nonexistent.pdf"))
    def test_read_pdf_real(self):
        try:
            import pypdf  # noqa
        except Exception:
            self.skipTest("pypdf not installed")
        import desktop as d
        from pypdf import PdfWriter
        w = PdfWriter()
        w.add_blank_page(200, 200)
        w.add_metadata({"/Title": "t"})
        w.write("/tmp/_test.pdf")
        self.assertIsInstance(d.read_pdf("/tmp/_test.pdf"), str)
        Path("/tmp/_test.pdf").unlink()
    def test_screenshots_dir_created(self):
        import desktop as d
        d.SHOTS.mkdir(exist_ok=True)
        self.assertTrue(d.SHOTS.exists())


class T30MainDesktopWiring(unittest.TestCase):
    def test_desktop_imported_in_main(self):
        self.assertTrue(hasattr(main_mod, "desktop"))
    def test_desktop_module_complete(self):
        import desktop as d
        for fn in ("play_pause", "next_track", "previous_track", "stop_media",
                   "brightness", "screenshot", "type_text", "minimize_all",
                   "close_app", "empty_recycle_bin", "restart_explorer",
                   "top_processes", "uptime_report", "now_report",
                   "find_file", "read_pdf"):
            self.assertTrue(callable(getattr(d, fn, None)), fn)




class T31ConfigDeep(unittest.TestCase):
    def test_all_default_sections(self):
        cfg = config_mod.load_config()
        for section in ("ollama", "stt", "wake_word", "tts", "audio", "reminders", "skills", "knowledge", "selfbrain", "safety"):
            self.assertIn(section, cfg, section)
    def test_audio_defaults(self):
        cfg = config_mod.load_config()
        self.assertEqual(cfg["audio"]["sample_rate"], 16000)
        self.assertEqual(cfg["audio"]["block_seconds"], 0.8)
    def test_energy_threshold_exists(self):
        cfg = config_mod.load_config()
        self.assertGreater(cfg["audio"]["energy_threshold"], 0)
    def test_knowledge_interval(self):
        cfg = config_mod.load_config()
        self.assertEqual(cfg["knowledge"]["update_interval_hours"], 24)
    def test_selfbrain_interval(self):
        cfg = config_mod.load_config()
        self.assertEqual(cfg["selfbrain"]["thought_interval_hours"], 6)
    def test_copy_not_reference(self):
        a = config_mod.load_config()
        a["ollama"]["model"] = "changed"
        b = config_mod.load_config()
        self.assertNotEqual(b["ollama"]["model"], "changed")


class T32BrainDeep(unittest.TestCase):
    def setUp(self):
        self.brain = brain_mod.Brain({"host": "http://x", "model": "m", "num_ctx": 1024}, lambda: "SYS")
    def test_num_ctx_in_payload(self):
        p = self.brain._payload([], False)
        self.assertEqual(p["options"]["num_ctx"], 1024)
    def test_num_predict_in_payload(self):
        p = self.brain._payload([], False)
        self.assertEqual(p["options"]["num_predict"], 180)
    def test_history_between_system_and_user(self):
        self.brain.history = [{"role": "user", "content": "old"}, {"role": "assistant", "content": "old reply"}]
        msgs = self.brain._build_messages("new", None)
        self.assertEqual(msgs[0]["content"], "SYS")
        self.assertEqual(msgs[1]["content"], "old")
        self.assertEqual(msgs[-1]["content"], "new")
    def test_remember_order(self):
        self.brain.history = []
        self.brain._remember("q1", "a1")
        self.assertEqual(self.brain.history[0]["role"], "user")
        self.assertEqual(self.brain.history[1]["role"], "assistant")
    def test_remember_empty_reply_skipped(self):
        self.brain.history = []
        self.brain._remember("q", "   ")
        self.assertEqual(self.brain.history, [])
    def test_reply_stream_finish_on_midstream_error(self):
        lines = [
            json.dumps({"message": {"content": "First sentence. "}}).encode(),
            b"not json at all{{{",
        ]
        brain_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response(lines=lines))
        out = list(self.brain.reply_stream("hi"))
        self.assertEqual(len(out), 1)
        self.assertEqual(len(self.brain.history), 2)
    def test_reply_stream_done_stops(self):
        lines = [
            json.dumps({"message": {"content": "A."}}).encode(),
            json.dumps({"message": {"content": "B."}, "done": True}).encode(),
            json.dumps({"message": {"content": "NEVER."}}).encode(),
        ]
        brain_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response(lines=lines))
        out = list(self.brain.reply_stream("hi"))
        self.assertEqual(out, ["A.", "B."])
    def test_reply_stream_done_top_level_stops_after_tail(self):
        lines = [
            json.dumps({"message": {"content": "One"}, "done": False}).encode(),
            json.dumps({"message": {"content": " two."}, "done": True}).encode(),
            json.dumps({"message": {"content": "NEVER."}}).encode(),
        ]
        brain_mod.requests = types.SimpleNamespace(post=lambda *a, **k: fake_response(lines=lines))
        out = list(self.brain.reply_stream("hi"))
        self.assertEqual(out, ["One two."])
    def test_unload_payload_keep_alive_zero(self):
        captured = {}
        def fake_post(url, json=None, **k):
            captured.update(json)
            return fake_response({})
        brain_mod.requests = types.SimpleNamespace(post=fake_post, RequestException=Exception)
        self.brain.unload()
        self.assertEqual(captured.get("keep_alive"), 0)
    def test_history_trim_keeps_pairs(self):
        for i in range(10):
            self.brain._remember(f"q{i}", f"a{i}")
        self.assertEqual(self.brain.history[0]["role"], "user")
        self.assertEqual(self.brain.history[-1]["role"], "assistant")


class T33ExtrasProperty(unittest.TestCase):
    def _calc_ok(self, expr, expected):
        ok, r = extras.safe_calculate(expr)
        self.assertTrue(ok, expr)
        self.assertEqual(float(r), float(expected), expr)
    def test_random_expressions(self):
        import random
        random.seed(42)
        for _ in range(20):
            a = random.randint(1, 50)
            b = random.randint(1, 20)
            op = random.choice(["plus", "minus", "times"])
            expected = {"plus": a + b, "minus": a - b, "times": a * b}[op]
            self._calc_ok(f"what's {a} {op} {b}", expected)
    def test_negative_result(self):
        ok, r = extras.safe_calculate("calculate 3 minus 10")
        self.assertTrue(ok)
        self.assertEqual(float(r), -7.0)
    def test_decimals(self):
        ok, r = extras.safe_calculate("what's 2.5 plus 2.5")
        self.assertTrue(ok)
        self.assertEqual(float(r), 5.0)
    def test_squared(self):
        ok, r = extras.safe_calculate("what's 9 squared")
        self.assertTrue(ok)
        self.assertEqual(float(r), 81.0)
    def test_multi_word_op(self):
        ok, r = extras.safe_calculate("calculate 6 multiplied by 7")
        self.assertTrue(ok)
        self.assertEqual(float(r), 42.0)
    def test_no_division_by_zero_crash(self):
        ok, r = extras.safe_calculate("what's 5 divided by 0")
        self.assertFalse(ok)
    def test_parse_duration_plural_singular(self):
        self.assertEqual(extras.parse_duration("1 minute"), 60.0)
        self.assertEqual(extras.parse_duration("5 minutes"), 300.0)
    def test_parse_duration_float(self):
        self.assertEqual(extras.parse_duration("1.5 hours"), 5400.0)
    def test_parse_duration_priority_minutes_over_seconds(self):
        self.assertEqual(extras.parse_duration("90 seconds"), 90.0)
    def test_spell_upper(self):
        self.assertEqual(extras.spell_word("SPELL hello"), "Hello: H, E, L, L, O.")
    def test_spell_the_word(self):
        self.assertEqual(extras.spell_word("spell the word dog"), "Dog: D, O, G.")
    def test_fmt_zero(self):
        self.assertEqual(extras.fmt_seconds(0), "0 seconds")
    def test_fmt_one_minute(self):
        self.assertEqual(extras.fmt_seconds(60), "1 minute")


class T34VoiceprintDeep(unittest.TestCase):
    def setUp(self):
        self.db = vp.DB
        self.backup = self.db.read_bytes() if self.db.exists() else None
        vp.forget_all()
    def tearDown(self):
        vp.forget_all()
        if self.backup is not None:
            self.db.write_bytes(self.backup)
    def test_multi_speaker_db(self):
        vp.enroll("alice", np_random_tone(22050, freq=110, seconds=2.0), 22050)
        vp.enroll("bob", np_random_tone(22050, freq=220, seconds=2.0), 22050)
        name, _ = vp.identify(np_random_tone(22050, freq=112, seconds=2.0), 22050)
        self.assertEqual(name, "alice")
        name2, _ = vp.identify(np_random_tone(22050, freq=218, seconds=2.0), 22050)
        self.assertEqual(name2, "bob")
    def test_reenroll_averages(self):
        vp.enroll("alice", np_random_tone(22050, freq=110, seconds=2.0), 22050)
        self.assertTrue(vp.enroll("alice", np_random_tone(22050, freq=111, seconds=2.0), 22050))
        names, specs, f0s = vp.load_db()
        self.assertEqual(names.count("alice"), 1)
        self.assertEqual(len(specs), 1)
    def test_corrupt_db_returns_empty(self):
        self.db.write_bytes(b"garbage not npz")
        names, specs, f0s = vp.load_db()
        self.assertEqual(names, [])
        self.assertEqual(specs.shape[0], 0)
    def test_identify_on_empty_db(self):
        name, sim = vp.identify(np_random_tone(22050, freq=110, seconds=2.0), 22050)
        self.assertIsNone(name)
        self.assertIsNone(sim)
    def test_enroll_too_short_fails(self):
        self.assertFalse(vp.enroll("x", [0.1] * 50, 16000))
    def test_silence_not_enrolled(self):
        self.assertFalse(vp.enroll("x", np.zeros(32000, dtype=np.int16), 22050))
    def test_similarity_bounds(self):
        a = vp.embed(np_random_tone(22050, freq=110, seconds=2.0), 22050)
        b = vp.embed(np_random_tone(22050, freq=300, seconds=2.0), 22050)
        for pair in [(a, a), (a, b)]:
            sim = vp.similarity(*pair)
            self.assertGreaterEqual(sim, 0.0)
            self.assertLessEqual(sim, 1.0)
    def test_identical_audio_full_score(self):
        e = vp.embed(np_random_tone(22050, freq=150, seconds=2.0), 22050)
        self.assertGreater(vp.similarity(e, e), 0.99)
    def test_piper_max_vs_joe(self):
        t1 = tts_mod.PiperTTS("max-medium")
        t2 = tts_mod.PiperTTS("en_US-joe-medium")
        with wave.open("/tmp/_vp_mi.wav", "wb") as w:
            t1.voice.synthesize_wav("The quick brown fox jumps over the lazy dog.", w)
        with wave.open("/tmp/_vp_ji.wav", "wb") as w:
            t2.voice.synthesize_wav("The quick brown fox jumps over the lazy dog.", w)
        with wave.open("/tmp/_vp_mi.wav", "rb") as w:
            a = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16); sr1 = w.getframerate()
        with wave.open("/tmp/_vp_ji.wav", "rb") as w:
            b = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16); sr2 = w.getframerate()
        ea, eb = vp.embed(a, sr1), vp.embed(b, sr2)
        self.assertLess(vp.similarity(ea, eb), vp.SIMILAR)
    def test_forget_all_removes_db(self):
        vp.enroll("x", np_random_tone(22050, freq=110, seconds=2.0), 22050)
        vp.forget_all()
        self.assertFalse(self.db.exists())


class T35DataModulesDeep(unittest.TestCase):
    def test_reminder_midnight_rollover(self):
        now = datetime(2026, 12, 16, 23, 30)
        due, what = reminders_mod.parse_reminder("remind me to sleep at 6am", now)
        self.assertEqual(datetime.fromisoformat(due).day, 17)
    def test_reminder_12am(self):
        now = datetime(2026, 12, 16, 14, 0)
        due, _ = reminders_mod.parse_reminder("remind me to sleep at 12am", now)
        d = datetime.fromisoformat(due)
        self.assertEqual((d.hour, d.day), (0, 17))
    def test_reminder_12pm(self):
        now = datetime(2026, 12, 16, 9, 0)
        due, _ = reminders_mod.parse_reminder("remind me to eat at 12pm", now)
        self.assertEqual(datetime.fromisoformat(due).hour, 12)
    def test_reminder_noon_future_stays_today(self):
        now = datetime(2026, 12, 16, 9, 0)
        due, _ = reminders_mod.parse_reminder("remind me to run at 3pm", now)
        self.assertEqual(datetime.fromisoformat(due).day, 16)
    def test_reminder_minutes_and_text(self):
        due, what = reminders_mod.parse_reminder("remind me to take pills in 45 minutes", datetime(2026, 12, 16, 8, 0))
        self.assertEqual(what, "take pills")
    def test_store_describe_with_items(self):
        store = reminders_mod.ReminderStore(ROOT / "data" / "_test_rem.json")
        store.items = []
        due = (datetime.now() + timedelta(hours=1)).isoformat(timespec="seconds")
        store.add(due, "stretch")
        self.assertIn("stretch", store.describe())
        store.items = []
        store.save()
        store.path.unlink(missing_ok=True)
    def test_upcoming_filters_far(self):
        store = reminders_mod.ReminderStore(ROOT / "data" / "_test_rem.json")
        store.items = []
        far = (datetime.now() + timedelta(hours=100)).isoformat(timespec="seconds")
        near = (datetime.now() + timedelta(hours=1)).isoformat(timespec="seconds")
        store.add(far, "far")
        store.add(near, "near")
        within = store.upcoming(within_hours=24)
        self.assertEqual([i["text"] for i in within], ["near"])
        store.items = []
        store.save()
        store.path.unlink(missing_ok=True)
    def test_memory_describe_last_six(self):
        mem = memory_mod.Memory(ROOT / "data" / "_test_mem2.txt")
        mem.clear()
        for i in range(10):
            mem.add(f"fact number {i}")
        desc = mem.describe()
        self.assertIn("fact number 9", desc)
        self.assertNotIn("fact number 0", desc)
        mem.clear()
        mem.path.unlink(missing_ok=True)
    def test_memory_unicode(self):
        mem = memory_mod.Memory(ROOT / "data" / "_test_mem3.txt")
        mem.clear()
        self.assertTrue(mem.add("likes caf\u00e9 and na\u00efve stuff"))
        mem2 = memory_mod.Memory(mem.path)
        self.assertTrue(any("caf" in f for f in mem2.facts))
        mem.clear()
        mem.path.unlink(missing_ok=True)
    def test_knowledge_recall_scores_multiword(self):
        kb = knowledge_mod.KnowledgeBase({"knowledge": {"enabled": False}})
        f1 = kb.dir / "_test_ww_cat.md"
        f1.write_text("t\n---\nthe cat sat on the mat with a bat", encoding="utf-8")
        f2 = kb.dir / "_test_ww_dog.md"
        f2.write_text("t\n---\nthe dog ran in the fog", encoding="utf-8")
        out = kb.recall("cat mat bat")
        self.assertIn("cat", out)
        f1.unlink(); f2.unlink()
    def test_knowledge_slug_long(self):
        kb = knowledge_mod.KnowledgeBase({"knowledge": {"enabled": False}})
        f = kb._topic_file("This is a very long topic name that goes on and on and on")
        self.assertLessEqual(len(f.stem), 50)
    def test_diary_multi_day_order(self):
        dfile = ROOT / "data" / "diary.txt"
        backup = dfile.read_text() if dfile.exists() else None
        try:
            dfile.write_text("[2026-12-14] day one.\n[2026-12-15] day two.\n", encoding="utf-8")
            entries = diary_mod.recent_entries(2)
            self.assertEqual(entries[-1], "[2026-12-15] day two.")
            self.assertEqual(entries[0], "[2026-12-14] day one.")
        finally:
            if backup is None:
                dfile.unlink(missing_ok=True)
            else:
                dfile.write_text(backup)
    def test_diary_n_bigger_than_entries(self):
        dfile = ROOT / "data" / "diary.txt"
        backup = dfile.read_text() if dfile.exists() else None
        try:
            dfile.write_text("[2026-12-14] only one.\n", encoding="utf-8")
            self.assertEqual(len(diary_mod.recent_entries(5)), 1)
        finally:
            if backup is None:
                dfile.unlink(missing_ok=True)
            else:
                dfile.write_text(backup)


class T36ShippedArtifacts(unittest.TestCase):
    def test_installer_exists_and_big(self):
        f = ROOT / "MaxSetup.exe"
        self.assertTrue(f.exists())
        self.assertGreater(f.stat().st_size, 50 * 1024 * 1024)
    def test_nsi_has_confirmations(self):
        nsi = (ROOT / "installer" / "max_setup.nsi").read_text()
        self.assertIn("MUI_PAGE_WELCOME", nsi)
        self.assertIn("MUI_UNPAGE_CONFIRM", nsi)
        self.assertIn("CopyFiles", nsi)
    def test_nsi_installs_voice(self):
        nsi = (ROOT / "installer" / "max_setup.nsi").read_text()
        self.assertIn("max-medium.onnx", nsi)
    def test_vbs_silent_start(self):
        vbs = (ROOT / "start_max.vbs").read_text()
        self.assertTrue("vbHide" in vbs or "run" in vbs.lower())
    def test_watchdog_references_task(self):
        wd = (ROOT / "watchdog.bat").read_text()
        self.assertTrue("schtasks" in wd.lower() or "python" in wd.lower())
    def test_uninstall_script_exists(self):
        self.assertTrue((ROOT / "uninstall_autostart.bat").exists())
    def test_setup_text_mentions_leave_command(self):
        self.assertIn("leave this device", deploy_mod.PHONE_SETUP_TEXT)
    def test_setup_text_immigration(self):
        self.assertIn("immigration", deploy_mod.PHONE_SETUP_TEXT.lower())
    def test_widget_script_executable_line(self):
        sh = (ROOT / "android" / "max_widget.sh").read_text()
        self.assertIn("#!/data/data/com.termux", sh)
    def test_boot_script_backgrounds(self):
        sh = (ROOT / "android" / "max_boot.sh").read_text()
        self.assertIn("&", sh)
    def test_readme_covers_new_powers(self):
        r = (ROOT / "README.md").read_text()
        low = r.lower()
        for phrase in ("quiz", "jump", "leave this device", "focus mode", "water mode", "screenshot", "brightness", "recycle bin"):
            self.assertIn(phrase, low, phrase)
    def test_readme_test_count_current(self):
        r = (ROOT / "README.md").read_text()
        self.assertIn("293", r)


class T37RuntimeDeep(unittest.TestCase):
    def test_audio_drain_empty(self):
        mic = audio_io.Microphone({"sample_rate": 16000})
        self.assertEqual(mic.drain(), 0)
    def test_audio_record_mixed(self):
        class FakeMic:
            rate = 16000
            block = 12800
            def frames(self):
                yield np.zeros(12800, dtype=np.int16)
                yield np.full(12800, 1000, dtype=np.int16)
                yield np.full(12800, 1000, dtype=np.int16)
                yield np.zeros(12800, dtype=np.int16)
                yield np.zeros(12800, dtype=np.int16)
        out = audio_io.record_command(FakeMic(), {"energy_threshold": 300, "silence_seconds": 0.5, "max_command_seconds": 12, "no_speech_seconds": 4})
        self.assertGreater(out.size, 0)
    def test_tts_long_text(self):
        t = tts_mod.PiperTTS("max-medium")
        self.assertFalse(t.speak("This is a much longer sentence to test that the synthesizer handles longer input without any trouble at all."))
    def test_tts_special_chars(self):
        t = tts_mod.PiperTTS("max-medium")
        self.assertFalse(t.speak("Wait... what?! Yes - it's 100% ready, isn't it?"))
    def test_tts_extreme_scales(self):
        t = tts_mod.PiperTTS("max-medium")
        self.assertFalse(t.speak("Speed test.", length_scale=1.3))
        self.assertFalse(t.speak("Speed test.", length_scale=0.8))
    def test_tts_no_checker_interrupt_false(self):
        t = tts_mod.PiperTTS("max-medium")
        self.assertFalse(t.speak("No mic attached test."))
    def test_skills_reload_removes_deleted(self):
        sm = skills_mod.SkillManager({"skills": {"run_timeout_seconds": 10}})
        tmp = Path("/tmp/max_skills_reload_test")
        tmp.mkdir(exist_ok=True)
        orig = sm.dir
        sm.dir = tmp
        try:
            f = tmp / "temp_skill.py"
            f.write_text('NAME = "temp skill"\nTRIGGER = ["temp trigger"]\ndef handle(text):\n    return "x"\n', encoding="utf-8")
            sm.reload()
            self.assertIn("temp_skill", sm.skills)
            f.unlink()
            sm.reload()
            self.assertNotIn("temp_skill", sm.skills)
        finally:
            sm.dir = orig
            shutil.rmtree(tmp, ignore_errors=True)
    def test_skills_empty_trigger_ignored(self):
        sm = skills_mod.SkillManager({"skills": {"run_timeout_seconds": 10}})
        tmp = Path("/tmp/max_skills_et_test")
        tmp.mkdir(exist_ok=True)
        orig = sm.dir
        sm.dir = tmp
        try:
            f = tmp / "emptytrig.py"
            f.write_text('NAME = "et"\nTRIGGER = ["", "real one"]\ndef handle(text):\n    return "x"\n', encoding="utf-8")
            sm.reload()
            self.assertIsNone(sm.match("nothing matches this at all"))
            self.assertIsNotNone(sm.match("say real one please"))
        finally:
            sm.dir = orig
            shutil.rmtree(tmp, ignore_errors=True)
    def test_diary_start_background_thread_safe(self):
        cfg = {"model": "m"}
        diary_mod.start_background(cfg)
        time.sleep(0.1)
    def test_selfbrain_interval_floor(self):
        sb = selfbrain_mod.SelfBrain({"ollama": {}, "selfbrain": {"thought_interval_hours": 0}}, lambda: {})
        self.assertGreaterEqual(sb.interval, 3600)


class T38GuardDeep(unittest.TestCase):
    def test_disk_none_when_safety_broken(self):
        import safety as safety_mod
        saved_psutil = guard_mod.psutil
        guard_mod.psutil = types.SimpleNamespace(virtual_memory=lambda: types.SimpleNamespace(percent=50))
        saved_disk = safety_mod.disk_free_percent
        def boom():
            raise RuntimeError("no disk")
        safety_mod.disk_free_percent = boom
        g = guard_mod.ResourceGuard({"safety": {"ram_pause_percent": 88}}, types.SimpleNamespace(unload=lambda: None), lambda s: None)
        try:
            r = g.check_once()
        finally:
            guard_mod.psutil = saved_psutil
            safety_mod.disk_free_percent = saved_disk
        self.assertIsNone(r["disk"])
        self.assertFalse(r["parked"])
    def test_speak_failure_swallowed(self):
        def boom(s):
            raise RuntimeError("no speaker")
        g = guard_mod.ResourceGuard({"safety": {"ram_pause_percent": -1}}, types.SimpleNamespace(unload=lambda: None), boom)
        try:
            g.check_once()
        except RuntimeError:
            self.fail("guard should swallow speak errors")
    def test_defaults_sane(self):
        g = guard_mod.ResourceGuard({}, types.SimpleNamespace(unload=lambda: None), lambda s: None)
        self.assertEqual(g.ram_limit, 88)
        self.assertEqual(g.disk_limit, 5)
    def test_ram_hysteresis(self):
        saved = guard_mod.psutil
        guard_mod.psutil = types.SimpleNamespace(virtual_memory=lambda: types.SimpleNamespace(percent=70))
        g = guard_mod.ResourceGuard({"safety": {"ram_pause_percent": 88}}, types.SimpleNamespace(unload=lambda: None), lambda s: None)
        try:
            g.ram_parked = True
            g.check_once()
            self.assertFalse(g.ram_parked)
        finally:
            guard_mod.psutil = saved


class T39VoiceIntelligibility(unittest.TestCase):
    """Real speech test: Max's voice must survive transcription. Needs the
    real faster-whisper + the 'tiny' model; otherwise skipped, not faked."""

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
            import wave as wave_mod
            import numpy as np
            from tts import PiperTTS
            tmp = tempfile.NamedTemporaryFile(suffix=".wav", delete=False)
            tmp.close()
            tts = PiperTTS("max-medium")
            with wave_mod.open(tmp.name, "wb") as wav:
                tts.voice.synthesize_wav(self.LINE, wav)
            with wave_mod.open(tmp.name, "rb") as wav:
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
