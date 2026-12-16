import hashlib
import shutil

import requests


def disk_report():
    usage = shutil.disk_usage("C:\\")
    free_gb = usage.free / 2**30
    total_gb = usage.total / 2**30
    pct = usage.free / usage.total * 100
    return f"You have {free_gb:.0f} gigabytes free out of {total_gb:.0f}. That is {pct:.0f} percent."


def disk_free_percent():
    usage = shutil.disk_usage("C:\\")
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
