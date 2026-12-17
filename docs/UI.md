# Heka UI — the face of the unnamed

A premium dark desktop interface for the Heka engine, built with **Qt 6
Widgets** in C++. It follows the architecture exactly as drawn:

```
┌─────────────────────────────────────────────┐
│  HEKA UI                                    │
│  Desktop interface · Animations · Settings  │
└──────────────────┬──────────────────────────┘
                   │  LocalEngine (localhost / soul.ini)
┌──────────────────▼──────────────────────────┐
│  EXISTING C++ HEKA ENGINE  (untouched)      │
│  Voice · Intents · Watchdog · soul.ini      │
│  ┌─────────┐  ┌───────────┐  ┌──────────┐   │
│  │  Ears   │  │   Brain   │  │  Mouth   │   │
│  │ whisper │  │ llama.cpp │  │  Piper   │   │
│  └─────────┘  └───────────┘  └──────────┘   │
└─────────────────────────────────────────────┘
```

**Voice remains the only door.** The UI has no text input, no chat box, no
command surface — by design, forever. The conversation stays spoken, in the
engine. The interface observes, reports, and configures.

## Identity

- **Palette:** near-black `#080B12`, panel `#101722`, ancient gold `#D6AD55`,
  electric turquoise `#36D6CB`, text `#E9EDF5`, muted `#8491A3`
- **Mark:** a geometric Eye of Horus with a golden energy center
  (`ui/assets/heka.svg` → `heka.ico`, recognizable at 32×32)
- **Glass panels**, gold hairline borders, one theme (Egyptian night) on purpose

## Screens

| Screen | Shows | Data source |
|---|---|---|
| Home | animated AI core (rotating gold ring, counter-rotating turquoise ring, orbiting particles, breathing sun-disc), name, state line, Ctrl+Alt+J hint, recent interactions | engine state |
| Brain | model, server status, RAM/CPU meters, model ladder cards | `llama-server` on 127.0.0.1:8317 |
| Voice | 23 voice cards with waveform strips, current main voice | soul.ini + pack |
| Personality | butler / friend / quiet cards, casual / formal register cards | soul.ini |
| Languages | 19 language cards, recognition + voice availability | voice pack |
| Hardware | CPU card, ring gauges (RAM / disk / battery) | PREVIEW until wired |
| Settings | autostart, tray, sounds, theme, version, data location | soul.ini |
| About | the mark, the meaning, the open-source parts | static |

Anything the engine does not yet publish is labeled **PREVIEW DATA** and
never passed off as real — including in screenshots.

## Integration layer (`ui/src/engine.h`)

One interface, `heka::HekaEngine`, two implementations:

- `MockEngine` — preview data for interface previews (clearly marked)
- `LocalEngine` — reads the real `soul.ini` (name, persona, register,
  voice) and polls the engine's live brain at `http://127.0.0.1:8317`
  (`/health`, `/v1/models`), falling back gracefully when the mind sleeps

**Planned, not faked:** a small localhost JSON endpoint inside the engine
(state: listening / thinking / speaking) that the UI will poll. When the
engine publishes it, the core on the Home screen reacts to listening and
speaking in real time. Nothing in the engine changes until then.

## Building

The UI builds with the engine (Qt 6 is auto-detected; without Qt the engine
still builds alone):

```bash
cmake -B build
cmake --build build --config Release
# produces heka.exe (the voice engine) and heka-ui.exe (this interface)
```

CI (`.github/workflows/build.yml`) builds both on every version tag,
deploys the Qt runtime with `windeployqt`, and ships them together in
`heka-windows-amd64.zip`.

## Screenshots (real renders, headless build)

| Home | Brain | Voice | Hardware |
|---|---|---|---|
| ![home](screenshots/home.png) | ![brain](screenshots/brain.png) | ![voice](screenshots/voice.png) | ![hardware](screenshots/hardware.png) |

![icon](screenshots/icon.png)

Regenerate any screenshot from a built binary:

```bash
QT_QPA_PLATFORM=offscreen HEKA_SCREENSHOT=home.png HEKA_TAB=0 ./heka-ui
```
