import ctypes
import subprocess
import time
from datetime import datetime, timezone
from pathlib import Path

import psutil

ROOT = Path(__file__).resolve().parent
SHOTS = ROOT / "screenshots"

VK_PLAY_PAUSE = 0xB3
VK_NEXT = 0xB0
VK_PREV = 0xB1
VK_STOP = 0xB2

APPS_EXE = {
    "chrome": "chrome.exe",
    "edge": "msedge.exe",
    "browser": "msedge.exe",
    "spotify": "spotify.exe",
    "notepad": "notepad.exe",
    "calculator": "CalculatorApp.exe",
    "task manager": "taskmgr.exe",
    "explorer": "explorer.exe",
    "files": "explorer.exe",
    "discord": "discord.exe",
    "vlc": "vlc.exe",
    "word": "winword.exe",
    "excel": "excel.exe",
}


def _windows():
    return ctypes.windll if hasattr(ctypes, "windll") else None


def media_key(vk):
    windll = _windows()
    if windll is None:
        return "Media keys only work on Windows."
    try:
        windll.user32.keybd_event(vk, 0, 0, 0)
        windll.user32.keybd_event(vk, 0, 2, 0)
        return "Done."
    except Exception:
        return "I couldn't press that key."


def play_pause():
    return media_key(VK_PLAY_PAUSE)


def next_track():
    return media_key(VK_NEXT)


def previous_track():
    return media_key(VK_PREV)


def stop_media():
    return media_key(VK_STOP)


def brightness(delta=None, set_percent=None):
    ps = _ps_command()
    if ps is None:
        return "Brightness control only works on Windows."
    if set_percent is not None:
        level = max(0, min(100, int(set_percent)))
    elif delta:
        current = _brightness_current()
        if current is None:
            return "This laptop's driver won't let me change brightness."
        level = max(0, min(100, int(current + delta * 100)))
    else:
        return "Brightness up, down, or set to a percent?"
    script = (
        "(Get-WmiObject -Namespace root/WMI -Class WmiMonitorBrightnessMethods)"
        f".WmiSetBrightness(1,{level})"
    )
    try:
        subprocess.run([ps, "-NoProfile", "-Command", script], capture_output=True, timeout=20)
        return f"Brightness set to {level} percent."
    except Exception:
        return "I couldn't change the brightness."


def _brightness_current():
    ps = _ps_command()
    if ps is None:
        return None
    try:
        r = subprocess.run(
            [ps, "-NoProfile", "-Command",
             "(Get-WmiObject -Namespace root/WMI -Class WmiMonitorBrightness).CurrentBrightness"],
            capture_output=True, text=True, timeout=20,
        )
        return float(r.stdout.strip())
    except Exception:
        return None


def _ps_command():
    import shutil

    return shutil.which("powershell")


def screenshot():
    ps = _ps_command()
    if ps is None:
        return "Screenshots only work on Windows."
    SHOTS.mkdir(exist_ok=True)
    name = datetime.now().strftime("shot_%Y%m%d_%H%M%S.png")
    path = SHOTS / name
    script = (
        "Add-Type -AssemblyName System.Windows.Forms,System.Drawing;"
        "$b = [System.Windows.Forms.SystemInformation]::VirtualScreen;"
        "$bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height;"
        "$g = [System.Drawing.Graphics]::FromImage($bmp);"
        "$g.CopyFromScreen($b.Left, $b.Top, 0, 0, $bmp.Size);"
        f"$bmp.Save('{path}'); $g.Dispose(); $bmp.Dispose()"
    )
    try:
        subprocess.run([ps, "-NoProfile", "-Command", script], capture_output=True, timeout=30)
        if path.exists():
            return f"Screenshot saved in my screenshots folder, called {name}."
        return "I took the shot but couldn't save it."
    except Exception:
        return "I couldn't take a screenshot."


def type_text(text):
    if not text:
        return "Type what? Say: type, then the words."
    windll = _windows()
    if windll is None:
        return "Typing only works on Windows."
    try:
        import os

        script = (
            "Add-Type -AssemblyName System.Windows.Forms;"
            f"[System.Windows.Forms.SendKeys]::SendWait('{text}')"
        )
        subprocess.run(
            ["powershell", "-NoProfile", "-Command", script],
            capture_output=True, timeout=20,
            creationflags=getattr(os, "CREATE_NO_WINDOW", 0),
        )
        return "Typed it."
    except Exception:
        return "I couldn't type that."


def minimize_all():
    ps = _ps_command()
    if ps is None:
        return "That only works on Windows."
    try:
        subprocess.run(
            [ps, "-NoProfile", "-Command",
             "(New-Object -ComObject Shell.Application).MinimizeAll()"],
            capture_output=True, timeout=20,
        )
        return "Everything's minimized. Clean desk."
    except Exception:
        return "I couldn't minimize the windows."


def close_app(name):
    low = name.lower().strip()
    exe = next((v for k, v in APPS_EXE.items() if k in low), None)
    if exe is None and not low.endswith(".exe"):
        exe = low.replace(" ", "") + ".exe"
    if exe is None:
        return f"I don't know how to close {name}."
    try:
        r = subprocess.run(["taskkill", "/IM", exe], capture_output=True, text=True, timeout=20)
        if "SUCCESS" in (r.stdout or "").upper() or r.returncode == 0:
            return f"Closed {name}. If it asks to save, I couldn't click that for you."
        return f"{name} isn't running, or Windows refused to close it."
    except Exception:
        return f"I couldn't close {name}."


def empty_recycle_bin():
    ps = _ps_command()
    if ps is None:
        return "That only works on Windows."
    try:
        subprocess.run(
            [ps, "-NoProfile", "-Command", "Clear-RecycleBin -Force -ErrorAction SilentlyContinue"],
            capture_output=True, timeout=30,
        )
        return "Recycle bin emptied. That space is free again."
    except Exception:
        return "I couldn't empty the recycle bin."


def restart_explorer():
    ps = _ps_command()
    if ps is None:
        return "That only works on Windows."
    try:
        subprocess.run(["taskkill", "/F", "/IM", "explorer.exe"], capture_output=True, timeout=20)
        time.sleep(1)
        subprocess.Popen([ps, "-NoProfile", "-Command", "Start-Process explorer.exe"])
        return "Taskbar restarted. Should feel fresh."
    except Exception:
        return "I couldn't restart the taskbar."


def top_processes(n=3):
    try:
        procs = []
        for p in psutil.process_iter(["name", "cpu_percent", "memory_percent"]):
            info = p.info
            if info["name"]:
                procs.append(info)
        procs.sort(key=lambda i: (i["memory_percent"] or 0) + (i["cpu_percent"] or 0), reverse=True)
        seen, top = set(), []
        for i in procs:
            key = i["name"].lower()
            if key in seen:
                continue
            seen.add(key)
            top.append(f"{i['name']} using {max(i['memory_percent'] or 0, i['cpu_percent'] or 0):.0f} percent")
            if len(top) >= n:
                break
        if not top:
            return "I couldn't read the process list."
        return "The heaviest things running: " + ". ".join(top) + "."
    except Exception:
        return "I couldn't read the process list."


def uptime_report():
    try:
        boot = psutil.boot_time()
        seconds = time.time() - boot
        hours = int(seconds // 3600)
        minutes = int((seconds % 3600) // 60)
        return (
            f"This laptop has been awake for {hours} hour" + ("s" if hours != 1 else "")
            + f" and {minutes} minute" + ("s" if minutes != 1 else "")
            + ". A restart every few days keeps Windows happy."
        )
    except Exception:
        return "I couldn't check the awake time."


def now_report():
    now = datetime.now()
    return now.strftime("It's %I:%M %p on %A, %B %d.").lstrip("0")


def find_file(name, roots=None, limit=20, timeout_seconds=15):
    if roots is None:
        home = Path.home()
        roots = [home / "Documents", home / "Desktop", home / "Downloads"]
    needle = name.lower().strip()
    if not needle:
        return "Find what? Say: find my file, then the name."
    matches = []
    started = time.time()
    for root in roots:
        if not root.exists():
            continue
        try:
            for path in root.rglob("*"):
                if time.time() - started > timeout_seconds or len(matches) >= limit:
                    break
                if needle in path.name.lower():
                    matches.append(str(path))
        except Exception:
            continue
        if len(matches) >= limit or time.time() - started > timeout_seconds:
            break
    if not matches:
        return f"I searched your folders for {name} and found nothing with that name."
    shown = "; ".join(Path(m).name for m in matches[:5])
    extra = f" and {len(matches) - 5} more" if len(matches) > 5 else ""
    return f"Found {len(matches)} match(es): {shown}{extra}. They're in your user folders."


def read_pdf(path):
    try:
        from pypdf import PdfReader
    except Exception:
        return "To read PDFs I need the pypdf package - it's a one-line install."
    try:
        reader = PdfReader(str(path))
        pages = min(3, len(reader.pages))
        text = " ".join((reader.pages[i].extract_text() or "") for i in range(pages))
        text = " ".join(text.split())
        if not text:
            return "That PDF has no readable text - it's probably scanned images."
        return f"It starts with: {text[:400]}"
    except Exception:
        return "I couldn't open that PDF."
