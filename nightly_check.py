from datetime import datetime, timedelta

from config import ROOT, load_config
from reminders import ReminderStore
from safety import disk_free_percent
from tts import make_tts

MUTED = ROOT / "data" / "muted.flag"


def main():
    if MUTED.exists():
        return
    cfg = load_config()
    warn = cfg.get("safety", {}).get("disk_warn_percent", 10)
    store = ReminderStore(ROOT / "data" / "reminders.json")

    lines = []
    pct = disk_free_percent()
    if pct < warn:
        lines.append(
            f"Quick warning: your C drive is at {pct:.0f} percent free. "
            "Time for a cleanup and a backup."
        )

    now = datetime.now()
    tomorrow = [
        i
        for i in store.upcoming(within_hours=24)
        if datetime.fromisoformat(i["due"]) >= now
    ]
    if tomorrow:
        first = tomorrow[0]
        due = datetime.fromisoformat(first["due"])
        stamp = due.strftime("%I:%M %p").lstrip("0")
        lines.append(f"You have {len(tomorrow)} reminder(s) coming up, the next at {stamp}.")

    lines.append("Nightly check done. Backup your files, drink some water, and sleep well.")
    text = " ".join(lines)

    tts = make_tts(cfg)
    tts.speak(text)


if __name__ == "__main__":
    main()
