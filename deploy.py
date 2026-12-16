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
4. For one-tap launch and auto-start on boot, see the android/ folder:
   README_ANDROID.txt walks you through Termux:Widget (home-screen icon)
   and Termux:Boot (starts himself when the phone boots).

This is immigration, not a visit: once he wakes up here he LIVES here,
permanently, even with no cable and no internet. He only leaves this phone
if you personally tell him "Max, leave this device".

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
mkdir -p ~/.shortcuts ~/.termux/boot
if [ -d /sdcard/Download/Max/android ]; then
  cp /sdcard/Download/Max/android/max_widget.sh ~/.shortcuts/Max 2>/dev/null
  cp /sdcard/Download/Max/android/max_boot.sh ~/.termux/boot/max_boot.sh 2>/dev/null
  chmod +x ~/.shortcuts/Max ~/.termux/boot/max_boot.sh 2>/dev/null
fi
echo "Done. Max lives here now."
echo "Run him:  python /sdcard/Download/Max/max_phone.py"
echo "Or add the Termux:Widget 'Max' icon to your home screen."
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
                "I've moved into your phone. Install Termux there and run "
                "bash /sdcard/Download/Max/phone_setup.sh - after that I live on the phone "
                "for good, with my own memories, even with no cable and no internet. "
                "I'm still right here too. This is home."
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
            f"I've put a full copy of myself on {drives[0]} - code, installer, and everything. "
            "Plug it into another PC and run MaxSetup.exe there once. After that I LIVE in that "
            "machine permanently: no internet needed, my own separate memories, and I only leave "
            "if you personally tell the me on that machine to leave this device. Still here, though."
        )

    bundle = build_bundle(export_root / "Max")
    return (
        f"I packed a full copy of myself into {bundle}. Plug in a USB stick or your phone "
        "and say jump again, and I move in over there for good. I never leave this laptop, "
        "though - this is home."
    )
