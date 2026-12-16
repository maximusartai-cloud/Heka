import json
import os
import platform
import shutil
import socket
from pathlib import Path

ROOT = Path(__file__).resolve().parent
DATA = ROOT / "data"


def probe():
    profile = {
        "hostname": socket.gethostname(),
        "os": platform.system(),
        "os_release": platform.release(),
        "machine": platform.machine(),
        "is_termux": "com.termux" in os.environ.get("PREFIX", "").lower(),
        "has_adb": shutil.which("adb") is not None,
    }
    try:
        import psutil

        memory = psutil.virtual_memory()
        profile["ram_gb"] = round(memory.total / 2**30, 1)
        profile["cpu_cores"] = psutil.cpu_count() or 0
        try:
            disk = shutil.disk_usage(os.path.expanduser("~"))
            profile["disk_free_gb"] = round(disk.free / 2**30, 1)
        except Exception:
            pass
        try:
            battery = psutil.sensors_battery()
            if battery is not None:
                profile["has_battery"] = True
        except Exception:
            profile["has_battery"] = False
    except Exception:
        profile["ram_gb"] = 0

    ram = profile.get("ram_gb", 0)
    mobile = profile["is_termux"]
    profile["abilities"] = {
        "full_voice": (not mobile) and ram >= 3.5,
        "wake_word": (not mobile) and ram >= 3.5,
        "local_brain": ram >= 3.5,
        "companion_text": True,
        "phone_commander": profile["has_adb"],
    }
    profile["notes"] = []
    if 0 < ram < 3.5:
        profile["notes"].append("low_ram: light settings applied")
    if mobile:
        profile["notes"].append("mobile: text companion mode")
    return profile


def adapt(cfg, profile):
    ram = profile.get("ram_gb", 0)
    if 0 < ram < 4:
        cfg.setdefault("stt", {})["model"] = "base"
        cfg.setdefault("ollama", {})["num_ctx"] = 1024
        cfg["ollama"]["keep_alive"] = "1m"
    return cfg


def save_profile(profile):
    try:
        DATA.mkdir(exist_ok=True)
        (DATA / "device_profile.json").write_text(
            json.dumps(profile, indent=2), encoding="utf-8"
        )
    except Exception:
        pass
