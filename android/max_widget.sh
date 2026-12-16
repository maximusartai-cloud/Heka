#!/data/data/com.termux/files/usr/bin/sh
# One-tap Max launcher (Termux:Widget shortcut)
cd /sdcard/Download/Max 2>/dev/null || exit 1
if [ ! -d .venv ] && [ -f phone_setup.sh ]; then
  bash phone_setup.sh
fi
PYTHON=$(command -v python || echo /data/data/com.termux/files/usr/bin/python)
exec "$PYTHON" max_phone.py
