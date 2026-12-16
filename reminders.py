import json
import re
import threading
import time
from datetime import datetime, timedelta
from pathlib import Path

UNIT_SECONDS = {
    "second": 1,
    "seconds": 1,
    "minute": 60,
    "minutes": 60,
    "hour": 3600,
    "hours": 3600,
    "day": 86400,
    "days": 86400,
}


def parse_reminder(text, now):
    t = " ".join(text.lower().split())
    m = re.search(r"remind me (?:to |about |that )?(.+)", t)
    if not m:
        return None, None
    body = m.group(1)

    m2 = re.search(r"\bin (\d+) (second|seconds|minute|minutes|hour|hours|day|days)\b", body)
    if m2:
        n = int(m2.group(1))
        due = now + timedelta(seconds=n * UNIT_SECONDS[m2.group(2)])
        what = body[: m2.start()].strip(" ,.")
        return due.isoformat(timespec="seconds"), what

    m3 = re.search(r"\bat (\d{1,2})(?::(\d{2}))?\s*(a\.?m\.?|p\.?m\.?)?\b", body)
    if m3:
        hour = int(m3.group(1))
        minute = int(m3.group(2) or 0)
        ap = (m3.group(3) or "").replace(".", "")
        if ap.startswith("p") and hour < 12:
            hour += 12
        if ap.startswith("a") and hour == 12:
            hour = 0
        due = now.replace(hour=hour, minute=minute, second=0, microsecond=0)
        if "tomorrow" in body or due <= now:
            due += timedelta(days=1)
        what = (body[: m3.start()] + " " + body[m3.end():])
        what = what.replace("tomorrow", " ").replace("today", " ")
        what = " ".join(what.split()).strip(" ,.")
        if what:
            return due.isoformat(timespec="seconds"), what
    return None, None


class ReminderStore:
    def __init__(self, path):
        self.path = Path(path)
        self.items = []
        if self.path.exists():
            self.items = json.loads(self.path.read_text(encoding="utf-8"))

    def save(self):
        self.path.parent.mkdir(parents=True, exist_ok=True)
        self.path.write_text(json.dumps(self.items, indent=2), encoding="utf-8")

    def add(self, due_iso, text):
        self.items.append({"text": text, "due": due_iso, "done": False})
        self.save()

    def due_now(self):
        now = datetime.now().isoformat(timespec="seconds")
        due = [i for i in self.items if not i["done"] and i["due"] <= now]
        for item in due:
            item["done"] = True
        if due:
            self.save()
        return due

    def upcoming(self, within_hours=None):
        now = datetime.now()
        result = []
        for item in self.items:
            if item["done"]:
                continue
            due = datetime.fromisoformat(item["due"])
            if within_hours is not None and due - now > timedelta(hours=within_hours):
                continue
            result.append(item)
        result.sort(key=lambda i: i["due"])
        return result

    def describe(self):
        items = self.upcoming()
        if not items:
            return "You have no reminders."
        parts = []
        for item in items[:5]:
            due = datetime.fromisoformat(item["due"])
            stamp = due.strftime("%A at %I:%M %p").lstrip("0")
            parts.append(f"{item['text']} on {stamp}")
        return "Here are your reminders. " + ". ".join(parts)


class ReminderChecker(threading.Thread):
    def __init__(self, cfg, store, speak):
        super().__init__(daemon=True)
        self.interval = cfg.get("check_interval_seconds", 20)
        self.store = store
        self.speak = speak

    def run(self):
        while True:
            time.sleep(self.interval)
            try:
                for item in self.store.due_now():
                    self.speak(f"Reminder: {item['text']}")
            except Exception:
                pass
