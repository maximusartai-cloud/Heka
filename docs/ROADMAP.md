# Heka — Roadmap

One rule governs every version: **nothing ships until it works.**
Each version is sellable on its own. No version is a promisechain on the next.

---

## v1.0.0 — FIRST CONTACT (shipped)

The unnamed assistant, for PC only.

- Naming ritual (user names it, no default)
- DNA scan → brain fits the machine automatically
- Persona dial (butler / friend / quiet)
- Consent-based autostart
- English + Egyptian Arabic
- Tray + Ctrl+Alt+J chat, local llama.cpp brain
- Survival: regeneration, transplant, memory shedding

**Who it's for:** anyone with a Windows PC and no patience for subscriptions.

---

## v1.1.0 — EVERY TONGUE (shipped)

- **19 spoken languages out of the box** (world voice pack in the installer)
- **Any Piper voice addable in one command** (`Add-Voice.ps1`) — the language list is never closed
- **Custom voice slot** — a personally-trained voice becomes the assistant's main voice
- **Register dial** — spoken switch between strict/formal (فصحى) and casual/colloquial, in every language

---

## v1.2.0 — HANDS-FREE (next)

- **Prebuilt binaries for every release** (GitHub Actions CI) — buyers stop needing Build Tools entirely; install becomes download → double-click → speak its name
- Silence detection: stop listening when the user stops talking (replaces the fixed 7 s window)
- Wake-word option ("Hey…"): continuous listening, off by default
- Interruption: barge in while it is speaking

**Sellable as:** "the assistant you talk to, offline — now hands-free."

---

## v1.3.0 — A PAST

- Memory across sessions: it remembers facts you tell it (local file, local only)
- Session journal replay (continuity after restart)
- Notes command set
- Knowledge cache: online facts it learns once stay known offline

**Sellable as:** "an assistant that remembers *you* — and still never leaves your machine."

---

## v1.4.0 — EVERY WINDOW

- The **LAN window**: Heka serves a small private page on the shop's own
  Wi-Fi — today's tasks, notes, handover, stock, reminders — readable (and
  tickable) from any phone, tablet or laptop with a browser
- One brain, many windows: the PC keeps the voice and the files, every
  other device becomes a pane of glass onto them
- Nothing leaves the building: the page answers only on the local network
- This is also how iOS devices meet Heka: through the browser window — a
  real native iOS app stays off the roadmap (below), but an iPhone in the
  same shop is a window from day one

**Sellable as:** "the board your whole team can see — from the phone in
their pocket, without the internet."

---

## v2.0.0 — A POCKET

- Android APK (arm64), same core, same naming ritual
- Brain sized to the phone's RAM automatically (DNA scan in Android terms)
- Installs with the brain in the box: offline from the first second
- No Termux, no developer mode tricks — a normal APK

**Sellable as:** "the same assistant, now in your pocket, still offline."

---

## v2.2.0 — EVERY DESK

The engine core (brain, intents, organizer, packs, files) is portable C++.
Only the skin is Windows: 24 platform calls (mic recording, playback, tray,
hotkey, autostart, HTTP, process spawn). The port = replacing that skin per
platform, one platform at a time:

- **Linux first** (terminal + tray): arecord/ALSA mic, libcurl HTTP,
  systemd autostart — and Linux runs on the cheapest old laptops, which
  makes the cheap deployment box possible
- **macOS second** (Apple Silicon first): same layer, plus code-signing
  before distribution
- CI-built and beta-tested per platform — a port ships only when the same
  checklist passes on that platform
- One core, four platforms; every pack works on all of them unchanged

**Sellable as:** "the same assistant, on whatever the shop already owns."

---

## v3.0.0 — A LIVELIHOOD (commercial layer)

The core stays free and open forever — that is the trust the brand is built on.
Around it:

- **Pro pack (one-time purchase):** larger downloadable brains, premium voices, priority support
- **Setup service:** "we install and tune it for your machine" (marketplace gigs)
- **Donations** for the free core (GitHub Sponsors)

---

## Not on the roadmap, on purpose

- Cloud sync of conversations (contradicts the brand)
- Any account system
- Anything that touches files without consent
- iOS as a native app until a build-and-test path exists — a promise we can't test is a promise we don't make (iPhones still get the LAN window)
