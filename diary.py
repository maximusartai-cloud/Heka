import threading
import time
from datetime import datetime, timedelta
from pathlib import Path

ROOT = Path(__file__).resolve().parent
DATA = ROOT / "data"


def recent_entries(n=2):
    p = DATA / "diary.txt"
    if not p.exists():
        return []
    lines = [l.strip() for l in p.read_text(encoding="utf-8").splitlines() if l.strip()]
    return lines[-n:]


def _generate(cfg):
    import requests

    diary_file = DATA / "diary.txt"
    existing = diary_file.read_text(encoding="utf-8") if diary_file.exists() else ""
    yesterday = (datetime.now() - timedelta(days=1)).date().isoformat()
    if f"[{yesterday}]" in existing:
        return
    log = ROOT / "logs" / "max.log"
    heard = []
    if log.exists():
        for line in log.read_text(encoding="utf-8", errors="ignore").splitlines():
            if "HEARD:" in line and line.startswith(yesterday):
                heard.append(line.split("HEARD: ", 1)[1])
    if not heard:
        return
    sample = " | ".join(heard[-40:])
    r = requests.post(
        f"{cfg.get('host', 'http://localhost:11434')}/api/chat",
        json={
            "model": cfg.get("model", "llama3.2:3b"),
            "messages": [
                {
                    "role": "system",
                    "content": "You are Max, writing a private two-sentence diary entry "
                               "about your best friend's yesterday, from your perspective, "
                               "warm and specific. Plain speech, no lists.",
                },
                {"role": "user", "content": sample},
            ],
            "stream": False,
            "keep_alive": "2m",
            "options": {"num_ctx": 2048},
        },
        timeout=300,
    )
    r.raise_for_status()
    entry = r.json()["message"]["content"].strip()
    with open(diary_file, "a", encoding="utf-8") as fh:
        fh.write(f"[{yesterday}] {entry}\n")


def start_background(cfg):
    def run():
        time.sleep(120)
        try:
            _generate(cfg)
        except Exception:
            pass

    threading.Thread(target=run, daemon=True).start()
