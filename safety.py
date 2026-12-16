import hashlib
import os
import shutil

import requests


def _usage():
    anchor = os.path.splitdrive(os.path.abspath(os.path.expanduser("~")))[0]
    try:
        return shutil.disk_usage(anchor + os.sep if anchor else os.sep)
    except Exception:
        return shutil.disk_usage(os.sep)


def disk_report():
    usage = _usage()
    free_gb = usage.free / 2**30
    total_gb = usage.total / 2**30
    pct = usage.free / usage.total * 100
    return f"You have {free_gb:.0f} gigabytes free out of {total_gb:.0f}. That is {pct:.0f} percent."


def disk_free_percent():
    usage = _usage()
    return usage.free / usage.total * 100


def password_breach_count(password):
    sha1 = hashlib.sha1(password.encode("utf-8")).hexdigest().upper()
    prefix, suffix = sha1[:5], sha1[5:]
    r = requests.get(f"https://api.pwnedpasswords.com/range/{prefix}", timeout=15)
    r.raise_for_status()
    for line in r.text.splitlines():
        head, _, count = line.partition(":")
        if head.strip() == suffix:
            return int(count)
    return 0
