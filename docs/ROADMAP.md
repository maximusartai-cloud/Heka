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
- **The name picks the voice** — male name → male voice, female name → female voice
- **One-double-click install** — `Install-Heka.bat` does everything; prebuilt program from Releases via CI; no developer tools, no terminal, ever

---

## v1.2.0 — HANDS-FREE (next)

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

## v2.0.0 — A POCKET

- Android APK (arm64), same core, same naming ritual
- Brain sized to the phone's RAM automatically (DNA scan in Android terms)
- Installs with the brain in the box: offline from the first second
- No Termux, no developer mode tricks — a normal APK

**Sellable as:** "the same assistant, now in your pocket, still offline."

---

## v2.2.0 — EVERY DESK

- Linux build (terminal + tray) — CI-built and beta-tested
- macOS build (Apple Silicon first) — CI-built and beta-tested
- One core, four platforms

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
- iOS until a build-and-test path exists — a promise we can't test is a promise we don't make
