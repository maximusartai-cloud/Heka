import re
import subprocess
import threading
import time

import psutil

from safety import disk_free_percent

APPS = {
    "chrome": "chrome",
    "edge": "msedge",
    "browser": "msedge",
    "calculator": "calc",
    "notepad": "notepad",
    "explorer": "explorer",
    "files": "explorer",
    "task manager": "taskmgr",
    "settings": "ms-settings:",
    "bluetooth": "ms-settings:bluetooth",
    "spotify": "spotify",
}


def vitals():
    v = {}
    try:
        battery = psutil.sensors_battery()
        if battery is not None:
            v["battery_percent"] = int(battery.percent)
            v["plugged_in"] = bool(battery.power_plugged)
    except Exception:
        pass
    try:
        v["memory_percent"] = round(psutil.virtual_memory().percent)
        v["cpu_percent"] = round(psutil.cpu_percent(interval=None))
    except Exception:
        pass
    return v


def body_report():
    parts = []
    try:
        battery = psutil.sensors_battery()
        if battery is not None:
            state = "plugged in" if battery.power_plugged else "on battery"
            parts.append(f"I'm {state} at {int(battery.percent)} percent.")
    except Exception:
        pass
    try:
        ram = psutil.virtual_memory().percent
        cpu = psutil.cpu_percent(interval=1)
        parts.append(f"Memory's at {ram:.0f} percent and my processor at {cpu:.0f} percent.")
    except Exception:
        pass
    try:
        parts.append(f"Disk has {disk_free_percent():.0f} percent free.")
    except Exception:
        pass
    return " ".join(parts) if parts else "I can't read my own vitals right now."


def power(action):
    if action == "shutdown":
        subprocess.Popen(["shutdown", "/s", "/t", "10"])
    elif action == "restart":
        subprocess.Popen(["shutdown", "/r", "/t", "10"])
    elif action == "sleep":
        subprocess.Popen(["rundll32.exe", "powrprof.dll,SetSuspendState 0,1,0"])
    elif action == "lock":
        subprocess.Popen(["rundll32.exe", "user32.dll,LockWorkStation"])


def cancel_power():
    subprocess.Popen(["shutdown", "/a"])


def neighbors_report():
    try:
        out = subprocess.run(["arp", "-a"], capture_output=True, text=True, timeout=20).stdout
    except Exception:
        return "I couldn't scan the network."
    devices = set()
    for line in out.splitlines():
        m = re.match(r"\s*(\d+\.\d+\.\d+\.\d+)\s+([0-9a-fA-F-]{12,17})\s+\w+", line)
        if not m:
            continue
        ip = m.group(1)
        if ip.startswith(("224.", "239.", "255.")):
            continue
        devices.add(ip)
    if not devices:
        return "I don't see any other devices on the network right now."
    ordered = sorted(devices)
    sample = ", ".join(ordered[:5])
    return f"I can see {len(ordered)} device(s) on the network. For example: {sample}."


def usb_report():
    try:
        r = subprocess.run(
            ["powershell", "-NoProfile", "-Command",
             "Get-PnpDevice -PresentOnly -Class USB | Select-Object -ExpandProperty FriendlyName"],
            capture_output=True,
            text=True,
            timeout=40,
        )
        names = [line.strip() for line in r.stdout.splitlines() if line.strip()]
    except Exception:
        return "I couldn't check my ports."
    if not names:
        return "Nothing is plugged into me right now."
    extra = f", and {len(names) - 4} more." if len(names) > 4 else "."
    return "Plugged into me: " + ", ".join(names[:4]) + extra


def volume(delta=None, mute=None):
    try:
        from ctypes import POINTER, cast

        from comtypes import CLSCTX_ALL
        from pycaw.pycaw import AudioUtilities, IAudioEndpointVolume
    except Exception:
        return "My audio control module isn't installed yet."
    try:
        device = AudioUtilities.GetSpeakers()
        interface = device.Activate(IAudioEndpointVolume._iid_, CLSCTX_ALL, None)
        control = cast(interface, POINTER(IAudioEndpointVolume))
        if mute is not None:
            control.SetMute(1 if mute else 0, None)
            return "Muted." if mute else "Unmuted."
        if delta:
            current = control.GetMasterVolumeLevelScalar()
            control.SetMasterVolumeLevelScalar(max(0.0, min(1.0, current + delta)), None)
            return "Volume up." if delta > 0 else "Volume down."
    except Exception:
        return "I couldn't change the volume."
    return "Done."


def open_app(name):
    target = None
    for key in sorted(APPS, key=len, reverse=True):
        if key in name:
            target = APPS[key]
            break
    if target is None:
        return f"I can open: {', '.join(sorted(set(APPS)))}."
    try:
        subprocess.Popen(["cmd", "/c", "start", "", target], shell=False)
        return f"Opening {name}."
    except Exception:
        return f"I couldn't open {name}."


def watch_battery(speak, interval=300):
    flags = {"warned20": False, "warned10": False}

    def loop():
        while True:
            try:
                battery = psutil.sensors_battery()
                if battery is not None and not battery.power_plugged:
                    pct = battery.percent
                    if pct <= 10 and not flags["warned10"]:
                        speak("I'm down to ten percent battery. Please plug me in soon.")
                        flags["warned10"] = True
                        flags["warned20"] = True
                    elif pct <= 20 and not flags["warned20"]:
                        speak("Battery's at twenty percent. Plug me in when you can.")
                        flags["warned20"] = True
                else:
                    flags["warned20"] = False
                    flags["warned10"] = False
            except Exception:
                pass
            time.sleep(interval)

    threading.Thread(target=loop, daemon=True).start()
