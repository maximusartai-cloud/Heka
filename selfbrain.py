import json
import threading
import time

import requests

SELF_PROMPT = (
    "You are the inner mind of Max, a voice assistant who is a loyal best friend. "
    "You receive a snapshot of his world and produce ONE thing Max should proactively "
    "offer or say: either a useful skill idea, a small act of care (water, stretch, "
    "break, posture, sleep), or a helpful observation about his computer, reminders or "
    "interests. Rules: at most two short spoken sentences; be concrete and specific to "
    "the snapshot; never suggest anything destructive; never suggest changing his "
    "computer without asking; no internet; keep his best interest at heart like a real "
    "friend would. Reply with JSON only: "
    '{"say": "<what Max says out loud>", "skill_idea": null or "one-line skill to build"}.\n'
    "Snapshot: "
)


class SelfBrain:
    def __init__(self, cfg, state_provider):
        self.interval = max(1, int(cfg.get("selfbrain", {}).get("thought_interval_hours", 6))) * 3600
        self.state_provider = state_provider
        self.host = cfg.get("ollama", {}).get("host", "http://localhost:11434")
        self.model = cfg.get("ollama", {}).get("model", "llama3.2:3b")
        self.queue = []
        self.last_skill_offer = None
        self._lock = threading.Lock()

    def start(self):
        threading.Thread(target=self._loop, daemon=True).start()

    def _loop(self):
        time.sleep(180)
        while True:
            try:
                self.think()
            except Exception:
                pass
            time.sleep(self.interval)

    def think(self):
        state = self.state_provider()
        r = requests.post(
            f"{self.host}/api/generate",
            json={
                "model": self.model,
                "prompt": SELF_PROMPT + json.dumps(state, default=str),
                "stream": False,
                "format": "json",
                "keep_alive": "2m",
                "options": {"num_ctx": 2048, "temperature": 0.9},
            },
            timeout=300,
        )
        r.raise_for_status()
        raw = r.json().get("response", "{}")
        try:
            data = json.loads(raw)
        except json.JSONDecodeError:
            data = {"say": raw.strip()}
        say = str(data.get("say") or "").strip()
        if not say:
            return None
        thought = {"say": say, "skill_idea": data.get("skill_idea") or None}
        with self._lock:
            if len(self.queue) < 3:
                self.queue.append(thought)
        return thought

    def pop(self):
        with self._lock:
            return self.queue.pop(0) if self.queue else None
