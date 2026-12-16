# Heka

**In ancient Egypt, *heka* was the force that turns a spoken word into reality. Nothing exists until it is named.**

That is exactly how this assistant is born. It has **no name** until you give it one. It has **no shape** until it reads the machine it lands on. And it has **no leash** — because it never leaves your computer.

- **You name it.** First contact, first question: *what do you call me?* No default, no brand name, no factory identity. It answers to what you call it, forever — or until you rename it.
- **It fits your machine.** At birth it reads the body it was born on — cores, RAM, disk, battery — and picks the brain that fits. A 4 GB old laptop gets a lean, instant brain; a 32 GB tower gets a deep one. Same product, own capability.
- **Offline forever.** No accounts. No API keys. No cloud. No subscriptions. The brain runs on your hardware as a local process. Pull the network cable — nothing changes.
- **Consent, not grabs.** It never adds itself to startup, never touches your files, never phones home. Autostart exists only if *you* say yes — asked inside the app, at first contact, revocable any time.

---

## Quick start (Windows)

1. Install **[Visual Studio Build Tools](https://visualstudio.microsoft.com/visual-studio-build-tools/)** with the *C++ desktop* workload, and [CMake](https://cmake.org/download/) — one time only. (Prebuilt releases are coming in v1.1 — see the roadmap.)
2. Download this repository: green **Code** button → *Download ZIP* → extract.
3. Open PowerShell in the extracted folder and run:

```powershell
powershell -ExecutionPolicy Bypass -File .\installer\Heka-Setup.ps1
```

The script finds or downloads the engine, downloads a brain that fits *your* RAM, builds the app, and puts a **Heka** shortcut on your desktop.

4. Launch it. It asks two things — **its name** and **how it should talk**. That is the whole ritual. Then press **Ctrl+Alt+J** any time to summon it.

## First contact

| It asks | Why |
|---|---|
| *What do you call me?* | A name given by a factory is a brand. A name given by you is a relationship. |
| *How should I talk?* Butler / Friend / Quiet | Three tones. Butler calls you *sir*. Friend teases. Quiet just answers. |
| *Wake up with your PC?* | Consent. It starts with Windows only if you say yes. |

## Commands

| Command | What it does |
|---|---|
| `/help` | everything it can do |
| `/scan` | re-reads your machine, live report |
| `/brain` | which brain it runs, and why that one |
| `/name x` | rename it — the ritual again |
| `/persona` | cycle tone: butler → friend → quiet |
| `/autostart` | toggle waking up with the PC |
| `/exit` | hide it (stays in the tray) |

## Bilingual by birth

English and **Egyptian Arabic** — real colloquial, not textbook Arabic. It mirrors whatever you write, and mixes naturally when you mix.

## Hardware guidance

| Your RAM | Brain it picks | Feel |
|---|---|---|
| 16 GB+ | Qwen3 8B | deep thinker |
| 6–15 GB | Qwen3 4B | smart and quick |
| under 6 GB | Llama 3.2 1B | instant, light |

Under memory pressure it sheds thinking depth on its own instead of crashing. If its brain dies, it regenerates — and transplants a smaller brain if the body cannot carry the first.

## Requirements

- Windows 10/11 (64-bit)
- 4 GB RAM minimum, any CPU from the last decade (CPU-only inference — no GPU needed)
- ~1–5 GB disk for the brain (one download)
- Internet once, for the first brain download. After that: never again.

## Privacy

There is nothing to leak. Your conversations never leave the machine — there is no server to send them to. The only network calls Heka ever makes are the first downloads of the open-source engine and brain, and every line of this product is in this repository for you to audit.

## Roadmap

See [docs/ROADMAP.md](docs/ROADMAP.md) — voice, memory, Android, Linux/macOS, and the commercial layer. Version by version, nothing ships until it works.

## License

MIT — see [LICENSE](LICENSE). The engine ([llama.cpp](https://github.com/ggml-org/llama.cpp)) and brains ([bartowski GGUF quants](https://huggingface.co/bartowski)) are the work of their respective open-source authors; Heka stands on their shoulders and says so.

---

*Heka v1.0.0 — an unnamed assistant is not yet born.*
