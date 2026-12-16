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

Then: double-click **`Start Max.bat`**. That is the whole setup.
He installs what is missing, downloads what is missing, wakes up, and
registers silent autostart for next boot. If the window says something is
missing, it tells you the exact one-line command to run.

To turn him off: `Stop Max.bat`. To update him: `git pull`, then start again.

## Everyday phrases

- "Hey Max" - wake him, then just talk
- "remember that my name is ..." / "what's my name"
- "make a skill that ..." / "list your skills" / "delete the skill called ..."
- "speak faster" / "speak slower"
- "go to sleep" / "wake up" / "stop listening" (quit)

## Troubleshooting

- **"Make sure Ollama is running"** - start the Ollama app from the Start menu,
  then double-click `Start Max.bat` again.
- **Anything else** - `git pull` in this folder, then `Start Max.bat`. If it
  still fails, send the window text to whoever built him.

## Tests

```
python tests/test_battery.py
```

51 checks: config, brain, memory, skills forge, wake logic, mood, guard,
device probe, wiring, voice intelligibility (end-to-end when faster-whisper is
installed; skipped otherwise).
