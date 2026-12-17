# Changelog

All notable changes to Heka are documented here.
This project follows [Semantic Versioning](https://semver.org/).

## [1.1.0] - every tongue

### Added
- **World voice pack** — the installer now brings **19 spoken languages** (English with two accents, Arabic, German, French, Spanish, Italian, Russian, Portuguese, Turkish, Mandarin, Japanese, Persian, Greek, Hindi, Ukrainian, Vietnamese, Thai, Swahili). Every voice is downloaded only if missing.
- **Any Piper voice, one command** — `installer/Add-Voice.ps1 -Path <voice path>` adds any voice from the piper-voices Hugging Face repository; the engine auto-detects every `.onnx` voice in its folder at startup. The language list is not fixed.
- **Custom voice slot** — train or obtain a Piper voice, drop the two files in `voice\piper\`, set `voice=<file>` in `soul.ini` (or `Add-Voice.ps1 -Main`): that voice becomes Heka's main voice for its language. Built for a personally-created voice.
- **Register dial** — *"talk formal"* switches to the strict standard register of whatever language is being spoken (فصحى, formal English, …); *"talk normal"* returns to casual spoken language. Spoken intent `[ACTION:register:formal|normal]`, remembered in `soul.ini`.
- **Script-based language routing** — the mouth is chosen from the actual characters of each reply (Arabic, Hebrew, Greek, Cyrillic, Devanagari, Bengali, Tamil, Thai, kana, han, hangul, Latin), with English fallback and last-resort first-voice fallback.
- **The name picks the voice** — at the naming ritual and at renaming, the brain judges the name's gender and draws a random voice from a male or female bank (three public voices each, all passing the whisper round-trip intelligibility test). The pick is remembered in `soul.ini`; neutral names keep automatic per-language routing.
- **The face arrives** — `heka-ui`, a Qt 6 desktop interface: animated Egyptian AI core, brain/voice/personality/languages/hardware/settings screens, Eye of Horus identity (`docs/UI.md`). Voice stays the only door: the UI has no text input. Separate layer, engine untouched; PREVIEW labels on every value the engine does not yet publish.
- **One-double-click install** — `installer/Install-Heka.bat`: the buyer saves one file and double-clicks it. No terminal, no Visual Studio, no CMake. The ready-made program comes from GitHub Releases (built by CI, `.github/workflows/build.yml`); building from source is only a silent fallback.
- Ears documentation corrected: whisper hears ~100 languages; replies answer in the user's language whatever it is.
- **Intent parser hardened** — a malformed `[ACTION:` tag (no closing bracket) no longer leaks into the spoken reply; found by the new ~21.7M-check fuzz battery (`tests/`, verbatim extraction of the engine's decision logic).
- **Voice lab, honestly labeled** — the NewVoice C++ port's five experimental voices appear on the Voice screen as lab cards showing their real gate status (all failed the whisper round-trip intelligibility test, `docs/VOICES.md`); they are previews, not mouths.

### Changed
- The mouth picker no longer assumes exactly two voices; voices are scanned, ranked (main voice → language match → English → first found), and used per reply.
- `VoiceReady` now requires at least one voice of any language, not two specific files.

[1.1.0]: https://github.com/maximusartai-cloud/Heka/releases/tag/v1.1.0
[1.0.0]: https://github.com/maximusartai-cloud/Heka/releases/tag/v1.0.0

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
