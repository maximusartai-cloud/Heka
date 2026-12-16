# Max

A local AI best friend who lives on your Windows laptop. He hears you, thinks,
speaks out loud, and builds his own new skills when you ask. No cloud, no API
keys - everything runs on your machine.

## What Max is

- **Hears:** always-on wake word ("Hey Max") + on-device speech recognition
- **Thinks:** a local LLM brain (llama3.2:1b via Ollama) with memory of facts
  you tell him, plus a RAM/disk safety guard
- **Speaks:** Piper neural voice (en_US-ryan-high), sentence-by-sentence as he
  thinks, with barge-in interrupt and adjustable speed
- **Grows:** say "Max, make a skill that..." and he writes, tests and loads the
  Python skill himself - no restart

That is all he is, on purpose. The lean core keeps him fast on modest hardware
(8GB RAM, no GPU).

## Setup

Prerequisites: Python 3.11 and Ollama.

```
winget install -e --id Python.Python.3.11
winget install -e --id Ollama.Ollama
```

Then in this folder, double-click in order:

1. `install_max.bat` - builds his environment, downloads his models, pulls his brain
2. `fix_max.bat` - force-syncs the folder to GitHub and tests voice + mic + ears
3. `register_autostart.bat` - silent start at boot + crash watchdog (optional)
4. `start_max.bat` - wake him up

## Everyday phrases

- "Hey Max" - wake him, then just talk
- "remember that my name is ..." / "what's my name"
- "make a skill that ..." / "list your skills" / "delete the skill called ..."
- "speak faster" / "speak slower"
- "go to sleep" / "wake up" / "stop listening" (quit)

## Troubleshooting

- **"Make sure Ollama is running"** - start the Ollama app from the Start menu,
  then restart Max.
- **Voice problems** - double-click `check_voice.bat` (plain-English diagnosis).
- **Anything else** - double-click `fix_max.bat`; it repairs the folder to match
  GitHub and tests every part, then tells you what's wrong.

## Tests

```
python tests/test_battery.py
```

50 checks: config, brain, memory, skills forge, wake logic, mood, guard,
device probe, wiring, voice intelligibility (end-to-end when faster-whisper is
installed; skipped otherwise).
