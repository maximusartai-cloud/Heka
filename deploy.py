import shutil
import subprocess
from pathlib import Path

import psutil

ROOT = Path(__file__).resolve().parent
IGNORE = {
    ".venv", "models", "logs", "data", "voice", "skills", "knowledge",
    "__pycache__", ".git", "exports",
}

PHONE_SETUP_TEXT = """Max's travel pack - how to wake him on an Android phone
========================================================
1. Install "Termux" from F-Droid (free) or the Play Store.
2. In Termux, allow storage access: termux-setup-storage
3. Run:  bash /sdcard/Download/Max/phone_setup.sh
4. Wait for the installs to finish, then run:  python max_phone.py
   Set MAX_HOST to your laptop's IP so phone-Max can reach his home brain.

Phone as commander (calling, opening apps, answering calls):
- The LAPTOP drives the phone over USB debugging ("adb"). On the phone:
  Settings > About phone > tap Build number 7 times, then enable
  USB debugging in Developer options, plug in, and accept the prompt.
- Then tell laptop-Max: "open WhatsApp on my phone", "call 555 1234 on my
  phone", "answer the call", "decline the call".

Honest note: the phone build is experimental. His brain (Ollama) is heavy for
a phone - if it won't run, the phone copy still works as a companion that
talks to this laptop over the network.
"""

PHONE_SETUP_SH = """#!/data/data/com.termux/files/usr/bin/sh
echo "Waking Max on this phone..."
pkg update -y
pkg install -y python
pip install --upgrade pip
pip install requests pyyaml numpy psutil
echo "Done. Run: python /sdcard/Download/Max/max_phone.py"
"""


def build_bundle(dest_dir):
    dest = Path(dest_dir)
    dest.mkdir(parents=True, exist_ok=True)
    for item in ROOT.iterdir():
        if item.name in IGNORE:
            continue
        target = dest / item.name
        try:
            if item.is_file():
                shutil.copy2(item, target)
            elif item.is_dir():
                shutil.copytree(item, target, dirs_exist_ok=True)
        except Exception:
            continue
    (dest / "PHONE_SETUP.txt").write_text(PHONE_SETUP_TEXT, encoding="utf-8")
    (dest / "phone_setup.sh").write_text(PHONE_SETUP_SH, encoding="utf-8")
    return dest


def removable_drives():
    drives = []
    try:
        for p in psutil.disk_partitions(all=False):
            if "removable" in (p.opts or "").lower():
                drives.append(p.mountpoint)
    except Exception:
        pass
    return drives


def phone_connected():
    try:
        out = subprocess.run(
            ["adb", "devices"], capture_output=True, text=True, timeout=10
        ).stdout
    except Exception:
        return False
    return any(line.endswith("\tdevice") for line in out.splitlines())


def jump(text):
    low = text.lower()
    export_root = ROOT / "exports"

    if "phone" in low:
        if phone_connected():
            bundle = build_bundle(export_root / "Max")
            target = "/sdcard/Download/Max"
            try:
                subprocess.run(["adb", "shell", "mkdir", "-p", target], timeout=20)
                subprocess.run(["adb", "push", str(bundle) + "/.", target], timeout=180)
            except Exception:
                return (
                    "The phone answered, but the copy failed. "
                    "My travel pack is waiting in my exports folder."
                )
            return (
                "I jumped to your phone. On the phone, install Termux, open it, and run: "
                "bash /sdcard/Download/Max/phone_setup.sh - and a copy of me wakes up there. "
                "And don't worry, I'm still right here. This is home."
            )
        build_bundle(export_root / "Max")
        return (
            "No phone answered the USB wire. Plug it in with file transfer enabled and say "
            "jump again - my travel pack is packed and waiting in my exports folder."
        )

    drives = removable_drives()
    if drives:
        bundle = build_bundle(export_root / "Max")
        dest = Path(drives[0]) / "Max"
        try:
            shutil.copytree(bundle, dest, dirs_exist_ok=True)
        except Exception:
            return "The USB device refused the copy."
        return (
            f"I've put a copy of myself on {drives[0]}. Plug it into another PC and run "
            "install_max.bat there, and I wake up in that machine too. Still here, though."
        )

    bundle = build_bundle(export_root / "Max")
    return (
        f"I packed a travel copy of myself into {bundle}. Plug in a USB stick or your phone "
        "and say jump again, and part of me hops over. I never leave this laptop, though - "
        "this is home."
    )
