# Changelog

All notable changes to Heka are documented here.
This project follows [Semantic Versioning](https://semver.org/).

## [1.0.0] - first contact

### Added
- **Voice-only interface** — no keyboard surface exists in the program. One hotkey (Ctrl+Alt+J): beep, speak ~7 s, beep, spoken answer. There are no typed commands, by design.
- **Spoken naming ritual** — first contact: the assistant speaks first ("I have no name"), the user speaks the name, it confirms aloud. No default name exists; an unnamed assistant does not speak.
- **Voice configuration** — persona (butler/friend/quiet), renaming, autostart consent, body report and model report are all spoken requests handled by an intent protocol; the brain marks the intent, the engine performs and confirms it by voice.
- **Local ears and mouths** — whisper.cpp (multilingual: Arabic + English) for hearing, Piper (English + Arabic voices) for speaking, auto-switched to match the reply's language.
- **DNA scan** — reads cores, RAM, disk and battery at birth and picks the brain (model, context depth, threads) that fits the body; spoken on request ("scan yourself").
- **Bilingual core** — native English + Egyptian Arabic, mirrors the user's language, mixes when the user mixes.
- **Self-fitting brain ladder** — picks Qwen3-8B / Qwen3-4B / Llama-3.2-1B by RAM; grows a brain from the internet if none exists locally (one-time); falls back to any local `.gguf`.
- **Survival systems** — watchdog regenerates a dead brain, transplants a smaller brain if the body cannot carry the current one, sheds context depth under memory pressure instead of crashing.
- **Tray presence** — lives in the system tray; left-click or Ctrl+Alt+J starts a voice round; tooltip shows its chosen name; spoken "goodbye" hides it.
- **Local HTTP brain** — llama.cpp `llama-server` as a hidden local process on port 8317. No cloud, no keys, ever.
- **Survival speech** — microphone, silence and brain failures are announced by voice, never by a console.

[1.0.0]: https://github.com/maximusartai-cloud/Max/releases/tag/v1.0.0
