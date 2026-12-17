# Heka

**In ancient Egypt, *heka* was the force that turns a spoken word into reality. Nothing exists until it is named — out loud.**

Heka is an AI assistant with **no keyboard interface. No typed commands. No text box.** You press one hotkey, a beep tells you it's listening, you speak, it thinks, it answers — out loud, in your language. You name it by speaking. You change its personality by speaking. You tell it goodbye, and it hides.

And it never leaves your machine.

- **Voice is the only door.** Ctrl+Alt+J → beep → speak (7 seconds) → beep → it answers aloud. That is the entire interface. There is nothing to type, ever.
- **You name it — by voice.** First contact: it speaks first. *"I have no name. What do you call me?"* You say the name. It confirms. It exists.
- **It fits your machine.** At birth it reads the body it was born on — cores, RAM, disk, battery — and picks the brain that fits. A 4 GB old laptop gets a lean, instant brain; a 32 GB tower gets a deep one.
- **Offline forever.** No accounts, no API keys, no cloud. Ears, mouths and brain all run locally as open-source components on your hardware.
- **Consent, spoken.** It asks — out loud — whether it may start with your PC. Nothing is installed into startup without your spoken yes.

---

## Quick start (Windows)

**The whole setup is one double-click.**

1. Save this one file: **[Install-Heka.bat](https://github.com/maximusartai-cloud/Heka/raw/main/installer/Install-Heka.bat)** (right-click → *Save as*).
2. Double-click it. If Windows shows a blue warning, click **More info → Run anyway** (normal for any installer that is not a big company).
3. Wait. It installs the engine, a brain fitted to your RAM, the **ears** (~100 languages understood), the **mouths** (19 languages spoken), fetches the ready-made Heka program, and **opens Heka by itself**.

4. Press **Ctrl+Alt+J** and **say its name**. From that moment, it exists.

No terminals. No Visual Studio. No CMake. Nothing to type — not even during install. (If no ready-made program has been published yet, the installer says so plainly and everything else is already in place.)

## First contact — spoken, not typed

| It says | You say |
|---|---|
| *"I have no name. What do you call me?"* | the name — any language |
| *"Should I be called ___? Say yes or no."* | yes / no |
| *"How should I talk? Say: butler, friend, or quiet."* | butler (polite, calls you *sir*) / friend (casual, teasing) / quiet (minimal, precise) |
| *"Should I wake up when this computer starts?"* | yes / no |

That's the whole ritual. Then you just talk.

## What you can say (all by voice)

- Talk normally — ask anything, in any language you speak, mixed freely
- *"Scan yourself"* — a spoken report of the machine it lives on
- *"Which brain do you run?"* — the model, the depth, and why
- *"Call yourself ___"* — renaming, by voice
- *"Be more friendly / be formal / be quieter"* — the persona dial
- *"Talk formal"* / *"talk normal"* — the strict register (فصحى, formal
  English) or the easy spoken register (Egyptian colloquial, casual English)
- *"Wake up with my PC"* / *"stop waking up with my PC"* — startup consent
- *"Goodbye"* — it hides to the tray, waiting for Ctrl+Alt+J

There are no slash commands because there is no keyboard.

## Multilingual by birth

It hears about **100 languages** (whisper) and speaks **19 out of the box**
(English + British accent, Arabic, German, French, Spanish, Italian, Russian,
Portuguese, Turkish, Mandarin, Japanese, Persian, Greek, Hindi, Ukrainian,
Vietnamese, Thai, Swahili) — switching voices automatically to match the
language it just said, in casual or formal register.

**Its name gives it its voice:** a male name earns a random male voice, a
female name a random female voice, drawn at the naming ritual and remembered.
And the list is never closed: **any Piper voice on Hugging Face** becomes a
new tongue in one command (`Add-Voice.ps1`), including a **custom voice you
train** — set it as the main voice and Heka speaks with that voice from then
on. (See `docs/VOICES.md` for how voices are tested before they are trusted.)

## A body for the face

Alongside the voice engine lives **heka-ui**, a premium dark desktop
interface (Qt 6): an animated Egyptian AI core, brain / voice / personality /
language / hardware dashboards, all honoring the one rule — **no text input
anywhere**. It reads the engine's `soul.ini` and local server; the engine
itself is untouched. See `docs/UI.md`.

## Hardware guidance

| Your RAM | Brain it picks | Feel |
|---|---|---|
| 16 GB+ | Qwen3 8B | deep thinker |
| 6–15 GB | Qwen3 4B | smart and quick |
| under 6 GB | Llama 3.2 1B | instant, light |

Under memory pressure it sheds thinking depth on its own instead of crashing. If its brain dies, it regenerates — and transplants a smaller brain if the body cannot carry the first.

## Requirements

- Windows 10/11 (64-bit)
- 4 GB RAM minimum, any CPU from the last decade (CPU-only — no GPU needed)
- A microphone. That's the interface.
- ~3 GB disk: brain (~1–5 GB) + ears and mouths (~1.5 GB) — all one-time downloads
- Internet once, for those downloads. After that: never again.

## Privacy

There is nothing to leak. Your voice is transcribed on your machine, thought about on your machine, and answered on your machine. No server, no account, no telemetry. Every line of the product is in this repository for you to audit.

## Roadmap

See [docs/ROADMAP.md](docs/ROADMAP.md). Next: prebuilt binaries (no Build Tools needed), hands-free listening with silence detection, memory across sessions, Android.

## License

MIT — see [LICENSE](LICENSE). Built on open shoulders: [llama.cpp](https://github.com/ggml-org/llama.cpp) (brain), [whisper.cpp](https://github.com/ggml-org/whisper.cpp) (ears), [Piper](https://github.com/rhasspy/piper) (mouths), [bartowski GGUF quants](https://huggingface.co/bartowski). Heka says so, loudly.

---

*Heka v1.0.0 — an unnamed assistant does not speak.*
