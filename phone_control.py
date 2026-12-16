import re
import subprocess

PACKAGES = {
    "whatsapp": "com.whatsapp",
    "youtube": "com.google.android.youtube",
    "spotify": "com.spotify.music",
    "maps": "com.google.android.maps",
    "camera": "com.android.camera",
    "instagram": "com.instagram.android",
    "gmail": "com.google.android.gm",
    "settings": "com.android.settings",
    "chrome": "com.android.chrome",
}


def _adb(*args, timeout=20):
    return subprocess.run(
        ["adb", *args], capture_output=True, text=True, timeout=timeout
    )


def phone_ready():
    try:
        out = _adb("devices", timeout=10).stdout
    except Exception:
        return False, (
            "The adb tool isn't installed on this laptop, so I can't reach phones yet. "
            "It comes with Android's platform tools."
        )
    if any(line.endswith("\tdevice") for line in out.splitlines()):
        return True, ""
    return False, (
        "No phone is connected and authorized. Plug it in and accept USB debugging "
        "on the phone screen."
    )


def open_app(name):
    ok, err = phone_ready()
    if not ok:
        return err
    low = name.lower()
    package = next((v for k, v in PACKAGES.items() if k in low), None) or low.strip()
    try:
        r = _adb(
            "shell", "monkey", "-p", package,
            "-c", "android.intent.category.LAUNCHER", "1",
        )
    except Exception:
        return "The phone stopped answering mid-command."
    if r.returncode == 0:
        return f"Opened {name} on your phone."
    return f"Couldn't open {name} on the phone - it may not be installed there."


def extract_number(text):
    digits = re.sub(r"\D", "", text)
    return digits if len(digits) >= 7 else None


def call(number):
    ok, err = phone_ready()
    if not ok:
        return err
    try:
        r = _adb(
            "shell", "am", "start",
            "-a", "android.intent.action.CALL", "-d", f"tel:{number}",
        )
    except Exception:
        return "The phone stopped answering mid-command."
    if r.returncode == 0:
        return f"Calling {number} from your phone."
    return "The phone refused the call command. Check that USB debugging allows it."


def answer_call():
    ok, err = phone_ready()
    if not ok:
        return err
    try:
        _adb("shell", "input", "keyevent", "79")
        return "Answered."
    except Exception:
        return "The phone didn't respond."


def decline_call():
    ok, err = phone_ready()
    if not ok:
        return err
    try:
        _adb("shell", "input", "keyevent", "6")
        return "Declined."
    except Exception:
        return "The phone didn't respond."
