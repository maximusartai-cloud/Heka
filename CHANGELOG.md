# Changelog

All notable changes to Heka are documented here.
This project follows [Semantic Versioning](https://semver.org/).

## [1.5.1] - the order lists are backed up

### Fixed
- **Nano-upgrade 002 — order-list backup** — `order_*.txt` files are now copied into the dated backup directory at every boot, like handovers and money CSVs. Missing order files are not a failure; if an order file cannot be copied, Heka says so honestly at boot ("Some order files could not reach today's backup") instead of claiming a complete backup. No voice behavior, format, inventory or order generation changed.
- **Nano-upgrade 003 — brand logo backup** — the logo file named in `brand.ini` now joins the dated backup at every boot, copied and read back to verify. No logo configured, or no logo file on disk, is not a failure; a failed or unverifiable copy reports honestly at boot. Branding behavior itself is untouched.

[1.5.0]: https://github.com/maximusartai-cloud/Heka/releases/tag/v1.5.0
[1.4.0]: https://github.com/maximusartai-cloud/Heka/releases/tag/v1.4.0

## [1.5.0] - the horizontal door

### Changed
- **The installer is an instrument, not an inventory** — the vertical 12-row checklist is gone. A horizontal journey strip (12 stones on one line: done = green, current = pulsing turquoise, failed = red X) with a light traveling the active stretch, one line saying what is happening now, rising motes and two slow rotating halos behind the Eye. Nothing about the device is stored — the "This PC:" line only shows what the auto spec detector just read (threads, memory, free space, RAM-fitted mind), the same DNA scan the engine repeats at every boot.
- **Downloads became unbreakable** — real HTTP with Range resume: a dropped connection continues where it stopped instead of restarting all over; 4 automatic attempts with backoff; TRY AGAIN keeps every finished piece (already-installed parts are verified and skipped, never re-downloaded); partial files are resumed across attempts.
- **Honest disk-space pre-flight** — before anything moves, the installer checks the drive for the RAM-fitted mind's need (~2-7 GB by tier) and says so plainly if it is not there.
- **The mind can no longer sink the ship** — if the mind download keeps failing, the installer finishes anyway and says so: on first run the engine grows its own brain (internet needed once). Degrade, never die.

### Fixed
- The v1.4.0 single-attempt `URLDownloadToFileA` failure on the multi-GB mind download — replaced with a resumable WinHTTP downloader.

[1.4.0]: https://github.com/maximusartai-cloud/Heka/releases/tag/v1.4.0
[1.3.0]: https://github.com/maximusartai-cloud/Heka/releases/tag/v1.3.0

## [1.4.0] - the Eye, engineered

### Changed
- **UI rebuilt to the design specification** (both windows, pure GDI, double-buffered, flicker-free):
  - Geometric **Eye of Horus** core (bezier eyelids, iris/pupil, marker strokes) inside a breathing instrument housing — gold at rest, turquoise while listening, a traveling arc on the ring, three thinking dots, three sound bars while speaking (deterministic patterns, no fake volume).
  - Exact layouts: installer 440x700 (path panel with in-panel BROWSE, 12-row checklist panel, right-aligned percentage, 7 px progress track, status + detail lines, three bottom buttons), main window 380x560 (title, "YOUR LOCAL INTELLIGENCE", status dot + text group, TALK button, divider + "100% LOCAL • PRIVATE • OFFLINE" with drawn dots).
  - Buttons: real hover/pressed states via mouse tracking, rounded 6-9 px, per-state colors; the installer's primary button reads INSTALL / LAUNCH HEKA / TRY AGAIN and disables while running; TALK shows LISTENING / THINKING / SPEAKING with a drawn microphone icon (capsule, U-arc, stand, base — no emoji).
  - Full palette adoption (success green, error red, panel raised/hover, borders), Segoe UI only, negative font heights, reused GDI objects, animation paused when minimized.
  - Installer checklist is now 12 **real** operations (folder, body, ears, wake-word ear, deep listener, voice engine, English + Arabic voices, brain runner, RAM-chosen mind, shortcuts, final verification) — every step verified on disk before "done", progress only ever reflects completed work.

## [1.3.0] - the door, the wake word, the first breath

### Added
- **The installer (`heka-setup.exe`, the door)** — a dark-gold desktop installer in the engine's own style: animated core, step checklist (body, ears, wake-word ear, deep listener, mouth, English + Arabic voices, brain runner, RAM-chosen mind, shortcuts), a live per-file progress bar, and honest failure messages with TRY AGAIN. One press installs everything Heka needs into `%LOCALAPPDATA%\Heka` and creates desktop + start-menu shortcuts; when it finishes the button becomes LAUNCH HEKA. Every download URL is verified live before shipping; after the installer runs once, **Heka never needs the internet again**. Shipped as `Heka-Windows.zip` (installer + engine in one download).
- **The wake word (no button needed)** — an always-listening ear hears Heka's name and starts the conversation by itself. It breathes in short 2.6 s sweeps, uses the tiny whisper model when present (light on the CPU), listens for the name in its common spellings, and **rests while Heka is talking or busy so it can never hear its own voice**. The window's TALK button (and the tray) remain only as the backup door.
- **First-run ritual auto-starts** — on the very first launch the naming ritual begins by itself: name, tone, voice, autostart consent — all spoken, zero clicks. The window footer and the tray balloon now point at the wake word, not the button.

### Fixed
- Removed the last "press Control Alt J" relic from the naming ritual's closing words.
- `gdi32` linked explicitly for the animated window (MinGW + MSVC).

[1.4.0]: https://github.com/maximusartai-cloud/Heka/releases/tag/v1.4.0
[1.3.0]: https://github.com/maximusartai-cloud/Heka/releases/tag/v1.3.0
[1.2.0]: https://github.com/maximusartai-cloud/Heka/releases/tag/v1.2.0

### Added
- **Voice notes** — "note this" saves a timestamped note; "read my notes" speaks them back (`heka_notes.txt`).
- **Shared task list** — "add a task", "read my tasks" (numbered), "task two is done" (`heka_tasks.txt`).
- **Proactive reminders** — "remind me in ten minutes to ..."; a background thread speaks the reminder when it is due, even if nobody is talking to Heka (`heka_reminders.txt`).
- **Shift handover** — one dated file per day; "add to the handover" appends, "read the handover" speaks it to the next shift (`handover_YYYY-MM-DD.txt`).
- **Work help** — the spoken help now lists the organizer.
- **CI build** — GitHub Actions builds `heka.exe` on Windows on every push, smoke-tests it, and attaches it to tagged releases; the installer's ready-made-program path now has something real behind it.
- Patient-data wall: the brain is instructed never to store patient information, diagnoses or medications; documented in `docs/WORK.md`.
- **Inventory pack (first work pack)** — drop `stock.csv` (name,quantity,minimum) next to the exe and Heka becomes the stock keeper: "is X available?", "what is running low?", "make the order list" writes `order_YYYY-MM-DD.txt` and speaks it. Heka never sends orders or contacts suppliers by itself — a human approves and sends. Documented in `docs/PACKS.md`.
- **The wireless board (LAN window)** — Heka serves a small private page on the shop's own Wi-Fi (port 8318): open tasks with a "done" tap, upcoming reminders with times, today's handover, last notes, running-low stock. Any phone, tablet or laptop with a browser becomes a window onto the work. Answers only on the local network; the voice stays the only way to add things.
- **White-label board** — `brand.ini` (name, color, logo file) re-dresses the board as the client's own place or industry: one logo upload, no rebuild, files only.
- **Supervisor eyes** — each worker gets a personal link (`/?who=Name`); every task they tick is recorded "(by Name)" — who did what, with nobody typing a word.
- **Money log** — spoken sales and expenses ("we sold twenty", "we spent twelve on bags") into a monthly CSV; "how much today" speaks in/out/net/entries. Every entry is **read back and confirmed by voice before it is saved** — no silent number ever becomes a record. The owner's take, countable and verifiable, no accounting jargon.
- **Automatic daily backup** — every data file (notes, tasks, reminders, handovers, money CSVs, stock, config) is copied to `backup\<date>\` at every boot. The trust answer to "what if the PC dies?".
- **Daily briefing** — "give me the day" speaks one summary: open tasks, today's money, low stock, upcoming reminders, today's handover. From feature list #62 of the universal-business-assistant map; the rest of that map is triaged in `docs/ROADMAP.md` terms: built / next / honest-never-yet.
- **Waste & loss tracking (Feature 001, spec by the product strategist)** — "record waste: two kilos of chicken because it spoiled" → read-back and spoken YES → `waste_log.csv` (timestamp, item, quantity, unit, reason, shift). "What did we waste today?", "how much chicken this week?", "what's our biggest waste reason?", "give me the waste report for this week". The board shows today/week totals and recent records, strictly read-only. Physical quantities only — never money values, never automatic stock deductions, never records without spoken confirmation.
- **Branch identity (Feature 002)** — `branch_profile.csv`: one-time spoken setup ("set up the branch"), stable local ID (BR-xxxx) that survives restarts, rename/details/status intents. New branch-aware records carry the branch ID. No sync, no cloud — stated out loud in the status.
- **Production tracking (Feature 003)** — append-only `production_log.csv`: "record production: twenty pieces of shirts, good" → voice confirmation → timestamp, branch, product, quantity, unit, good/rejected, shift. "Production today", per-product reports, and "which shift produced more". Never deducts inventory, never assigns output to employees.
- **Supplier records (Feature 004)** — append-only `supplier_log.csv` as an event history (ADD/UPDATE/DEACTIVATE) resolved to current state: add, rename, deactivate, list, find. Business descriptions only — no personal contact or financial data, never places orders or contacts anyone. Every mutation voice-confirmed.
- **Appointments & calendar (Feature 005)** — event history (`appointments.csv`, ADD/CANCEL/COMPLETE resolved like the party logs): "add an appointment: meet the supplier, tomorrow at ten" → full date/time read-back → voice YES → saved with APT-id. Today and upcoming in chronological order, find, cancel, complete — history never erased. Relative dates resolved by the brain from the current date; ambiguous dates are asked about, never guessed.
- **Customer records (Feature 006)** — `customer_log.csv` event history, same pattern as suppliers: add, rename, deactivate, list (active only), find. Notes are business descriptions only — no phone numbers, addresses, payment or personal data, ever. Multiple name matches ask for the ID instead of guessing.
- **Weekly spoken report (Feature 007)** — "the weekly report" / "previous week" / custom range: tasks, money in/out/net, waste + top reason, production good/rejected, active suppliers/customers, appointment outcomes — computed from source records; missing data is spoken as missing, never as zero; end-before-start rejected.
- **Nano-upgrade 001 — appointment branch identity** — new appointment events carry the branch ID (like production/suppliers/customers); legacy rows stay readable as `unknown`; history untouched, behavior unchanged.
- **Work-pack guide** — `docs/PACKS.md` now maps the same engine onto six trades (pharmacy, restaurant/kitchen, security, workshop/garage, hotel front desk, tutoring center) with files, spoken commands and walls for each — all running on today's engine, no code per pack.

### Fixed
- The engine now compiles cleanly with MinGW (missing `wininet.h` declaration declared locally, `GenderFromName`/`ShowBalloon` forward-declared) and links into a working `heka.exe`.
- Speech is serialized behind a mutex and reminders use their own wav file, so a due reminder can no longer collide with a reply being spoken.

[1.1.0]: https://github.com/maximusartai-cloud/Heka/releases/tag/v1.1.0

## [1.1.0] - every tongue

### Added
- **World voice pack** — the installer now brings **19 spoken languages** (English with two accents, Arabic, German, French, Spanish, Italian, Russian, Portuguese, Turkish, Mandarin, Japanese, Persian, Greek, Hindi, Ukrainian, Vietnamese, Thai, Swahili). Every voice is downloaded only if missing.
- **Any Piper voice, one command** — `installer/Add-Voice.ps1 -Path <voice path>` adds any voice from the piper-voices Hugging Face repository; the engine auto-detects every `.onnx` voice in its folder at startup. The language list is not fixed.
- **Custom voice slot** — train or obtain a Piper voice, drop the two files in `voice\piper\`, set `voice=<file>` in `soul.ini` (or `Add-Voice.ps1 -Main`): that voice becomes Heka's main voice for its language. Built for a personally-created voice.
- **Register dial** — *"talk formal"* switches to the strict standard register of whatever language is being spoken (فصحى, formal English, …); *"talk normal"* returns to casual spoken language. Spoken intent `[ACTION:register:formal|normal]`, remembered in `soul.ini`.
- **Script-based language routing** — the mouth is chosen from the actual characters of each reply (Arabic, Hebrew, Greek, Cyrillic, Devanagari, Bengali, Tamil, Thai, kana, han, hangul, Latin), with English fallback and last-resort first-voice fallback.
- **The name picks the voice** — at the naming ritual and at renaming, the brain judges the name's gender and draws a random voice from a male or female bank (three public voices each, all passing the whisper round-trip intelligibility test). The pick is remembered in `soul.ini`; neutral names keep automatic per-language routing.
- Ears documentation corrected: whisper hears ~100 languages; replies answer in the user's language whatever it is.

### Changed
- The mouth picker no longer assumes exactly two voices; voices are scanned, ranked (main voice → language match → English → first found), and used per reply.
- `VoiceReady` now requires at least one voice of any language, not two specific files.

[1.1.0]: https://github.com/maximusartai-cloud/Max/releases/tag/v1.1.0
[1.0.0]: https://github.com/maximusartai-cloud/Max/releases/tag/v1.0.0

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
