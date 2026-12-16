# Changelog

All notable changes to Heka are documented here.
This project follows [Semantic Versioning](https://semver.org/).

## [1.0.0] - first contact

### Added
- **Naming ritual** — first run asks the user for a name and a tone. No default name exists; an unnamed assistant does not speak. Rename any time with `/name`.
- **DNA scan** — reads cores, RAM, disk and battery at birth and picks the brain (model, context depth, threads) that fits the body. `/scan` re-reads live.
- **Persona dial** — three tones: `butler` (polite, "sir"), `friend` (casual, teasing), `quiet` (minimal, precise). Cycle with `/persona`.
- **Consent autostart** — never registers itself at startup without an explicit yes, asked inside the app. Toggle any time with `/autostart`.
- **Bilingual core** — native English + Egyptian Arabic, mirrors the user's language, mixes when the user mixes.
- **Self-fitting brain ladder** — picks Qwen3-8B / Qwen3-4B / Llama-3.2-1B by RAM; grows a brain from the internet if none exists locally (one-time); falls back to any local `.gguf`.
- **Survival systems** — watchdog regenerates a dead brain, transplants a smaller brain if the body cannot carry the current one, sheds context depth under memory pressure instead of crashing.
- **Tray presence** — lives in the system tray, Ctrl+Alt+J to summon the chat, tooltip shows its chosen name.
- **Local HTTP brain** — llama.cpp `llama-server` as a hidden local process on port 8317. No cloud, no keys, ever.

[1.0.0]: https://github.com/maximusartai-cloud/Max/releases/tag/v1.0.0
