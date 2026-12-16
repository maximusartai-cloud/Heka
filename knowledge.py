import re
import threading
import time
from datetime import datetime
from pathlib import Path
from urllib.parse import quote

import requests

ROOT = Path(__file__).resolve().parent
KB_DIR = ROOT / "knowledge"
HEADERS = {"User-Agent": "Max-local-assistant/1.0 (personal, offline-first)"}


def first_sentences(text, n=2):
    parts = re.split(r"(?<=[.!?])\s+", " ".join(text.split()))
    return " ".join(parts[:n]).strip()


class KnowledgeBase:
    def __init__(self, cfg):
        self.dir = KB_DIR
        self.dir.mkdir(exist_ok=True)
        knowledge_cfg = cfg.get("knowledge", {})
        self.enabled = knowledge_cfg.get("enabled", True)
        self.interval = knowledge_cfg.get("update_interval_hours", 24) * 3600
        self.pending = []
        self._lock = threading.Lock()

    def _topic_file(self, topic):
        slug = re.sub(r"[^a-z0-9]+", "-", topic.lower()).strip("-")[:50] or "topic"
        return self.dir / f"{slug}.md"

    def _wiki_extract(self, topic):
        s = requests.get(
            "https://en.wikipedia.org/w/api.php",
            params={"action": "query", "list": "search", "srsearch": topic, "format": "json", "srlimit": 1},
            headers=HEADERS,
            timeout=20,
        )
        s.raise_for_status()
        hits = s.json().get("query", {}).get("search", [])
        if not hits:
            return None
        title = hits[0]["title"]
        r = requests.get(
            f"https://en.wikipedia.org/api/rest_v1/page/summary/{quote(title)}",
            headers=HEADERS,
            timeout=20,
        )
        r.raise_for_status()
        data = r.json()
        extract = (data.get("extract") or "").strip()
        if not extract:
            return None
        return title, extract

    def look_up(self, topic):
        try:
            result = self._wiki_extract(topic)
        except Exception:
            return "I couldn't reach the internet right now."
        if not result:
            return f"I found nothing about {topic}."
        title, extract = result
        path = self._topic_file(topic)
        stamp = datetime.now().strftime("%Y-%m-%d %H:%M")
        body = (
            f"# {title}\nsource: Wikipedia\nfirst learned: {stamp}\n---\n{extract}\n"
        )
        if not path.exists():
            path.write_text(body, encoding="utf-8")
        else:
            existing = path.read_text(encoding="utf-8")
            path.write_text(existing.replace("---\n", f"---\n[re-looked-up {stamp}]\n", 1), encoding="utf-8")
            if extract not in existing:
                path.write_text(existing + f"\n\n## Update ({stamp})\n{extract}\n", encoding="utf-8")
        return first_sentences(extract, 3) + " I saved that to my knowledge."

    def recall(self, topic):
        words = set(re.findall(r"[a-z0-9]+", topic.lower()))
        best, best_score = None, 0
        for f in self.dir.glob("*.md"):
            try:
                content = f.read_text(encoding="utf-8").lower()
            except OSError:
                continue
            score = sum(1 for w in words if w and w in content)
            if score > best_score:
                best, best_score = f, score
        if not best:
            return None
        body = best.read_text(encoding="utf-8")
        body = body.split("---", 1)[-1]
        return first_sentences(body, 4)

    def refresh_all(self):
        updated = []
        for f in self.dir.glob("*.md"):
            topic = f.stem.replace("-", " ")
            try:
                result = self._wiki_extract(topic)
            except Exception:
                continue
            if not result:
                continue
            _, extract = result
            try:
                existing = f.read_text(encoding="utf-8")
            except OSError:
                continue
            if extract and extract not in existing:
                stamp = datetime.now().strftime("%Y-%m-%d")
                with open(f, "a", encoding="utf-8") as fh:
                    fh.write(f"\n\n## Update ({stamp})\n{extract}\n")
                updated.append(topic)
        return updated

    def collect_pending(self):
        with self._lock:
            news, self.pending = self.pending, []
        return news

    def _loop(self):
        time.sleep(60)
        while True:
            try:
                updated = self.refresh_all()
                if updated:
                    with self._lock:
                        self.pending.extend(updated)
            except Exception:
                pass
            time.sleep(self.interval)

    def start(self):
        if self.enabled:
            threading.Thread(target=self._loop, daemon=True).start()
