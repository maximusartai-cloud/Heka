#!/data/data/com.termux/files/usr/bin/sh
# Max auto-start on phone boot (Termux:Boot)
sleep 20
cd /sdcard/Download/Max 2>/dev/null || exit 1
PYTHON=$(command -v python || echo /data/data/com.termux/files/usr/bin/python)
"$PYTHON" max_phone.py >> /sdcard/Download/Max/logs/phone_boot.log 2>&1 &
