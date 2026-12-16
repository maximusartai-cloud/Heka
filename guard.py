import logging
import threading
import time

import psutil


class ResourceGuard:
    """Watches the laptop's RAM and disk so Max never becomes a burden.
    If memory runs hot he parks his own brain; if disk runs low he warns once."""

    def __init__(self, cfg, brain, speak, check_interval=300):
        safety = cfg.get("safety", {})
        self.ram_limit = safety.get("ram_pause_percent", 88)
        self.disk_limit = safety.get("disk_panic_percent", 5)
        self.brain = brain
        self.speak = speak
        self.check_interval = check_interval
        self.ram_parked = False
        self._last_park_say = 0.0
        self._last_disk_warn = 0.0
        self._lock = threading.Lock()

    def check_once(self):
        now = time.time()
        ram = psutil.virtual_memory().percent
        if ram >= self.ram_limit and not self.ram_parked:
            self.ram_parked = True
            try:
                self.brain.unload()
            except Exception:
                pass
            logging.warning("RAM at %s%% - parked the brain to protect the laptop", ram)
            if now - self._last_park_say > 1800:
                self._last_park_say = now
                try:
                    self.speak(
                        "Your memory is running hot, so I parked my brain for a bit. "
                        "The laptop stays fast. Say anything to wake me up properly."
                    )
                except Exception:
                    pass
        elif ram < self.ram_limit - 10:
            self.ram_parked = False

        try:
            import shutil
            from pathlib import Path as _Path

            root = _Path.home().anchor or "/"
            usage = shutil.disk_usage(root)
            pct = round(usage.free / usage.total * 100, 1)
        except Exception:
            return {"ram": ram, "disk": None, "parked": self.ram_parked}
        if pct <= self.disk_limit and now - self._last_disk_warn > 86400:
            self._last_disk_warn = now
            try:
                self.speak(
                    "Heads up: your disk is almost full. I can't protect your files "
                    "from a full drive - please clean up or back up soon."
                )
            except Exception:
                pass
        return {"ram": ram, "disk": pct, "parked": self.ram_parked}

    def start(self):
        def loop():
            time.sleep(120)
            while True:
                try:
                    self.check_once()
                except Exception:
                    pass
                time.sleep(self.check_interval)

        threading.Thread(target=loop, daemon=True).start()
