# Max — your local, private, always-listening AI buddy

Max runs **100% on your laptop**. No API keys, no cloud, no monthly bill. Your voice never
leaves the machine.

What you get:

- **Always listening** for the wake word **"Hey Max"** — he answers to his own name out of
  the box, using a small local speech model that only checks audio when someone is talking.
- **Voice conversations** powered by local speech-to-text (Whisper), a local brain (Ollama,
  Llama 3.2 3B), and a local voice (Piper — or your own cloned voice, see step 7).
- **IRL reminders**: say *"Remind me to take my pills at 9pm"* or *"Remind me to drink water in 30 minutes"*.
- **Safety checks**: disk space, nightly check-in, password breach check (typed, never spoken).
- **Auto-start on boot**, a watchdog that restarts him if he crashes, and a RAM saver: the brain
  unloads itself ~2 minutes after you stop talking.
- **Mute + kill switch**: say *"Max, mute yourself"* / *"Max, unmute yourself"*, and
  *"Max, shutdown protocol"* to stop him completely.

Honest expectations on 8GB RAM with an i3-N305: Max is a charming, helpful buddy — not ChatGPT.
First answers after the brain wakes up take ~5–15 seconds; then it's much faster.

---

## Step 0 — Install the two big things (one time)

Open **PowerShell** (press Start, type `powershell`, press Enter) and run these two lines:

```powershell
winget install -e --id Python.Python.3.11
winget install -e --id Ollama.Ollama
```

Restart the laptop when both finish. Ollama starts itself in the background — that's normal.

## Step 1 — Download the installer

In this repo, download **`MaxSetup.exe`** (that's the whole thing — Max's voice model is
bundled inside it). No ZIP, no Python, nothing else.

## Step 2 — Run the real setup wizard

Double-click **`MaxSetup.exe`**. A proper Windows setup wizard opens:

1. **Welcome** — what Max is, in plain words
2. **License** — MIT, one page
3. **Components** — pick what to install (core is required; Windows integration, Desktop and
   Start Menu shortcuts are your choice, with descriptions)
4. **Install location** — defaults to `C:\Users\You\max`
5. **Installing** — real progress bar with a detailed log: detects/installs Python and Ollama
   (via winget, only if missing), installs his packages, downloads ears + wake word + brain
6. **Finish** — checkbox: *Wake Max up now (first conversation)*

There's a full uninstaller too (`Uninstall Max.exe` in the max folder, plus Start Menu).

Prefer the scripts? `Install Max.bat` (graphical PowerShell wizard) and `install_max.bat`
(console) still exist and do the same job.

## Step 3 — First run (test it)

Double-click **`start_max.bat`** (a black window appears — keep it open while testing).
Say: **"Hey Max"** … wait for Max to acknowledge … then say anything, like
*"tell me a joke"*. He replies out loud. When happy, close the window.

## Step 4 — Make him start automatically in the background

Double-click **`register_autostart.bat`**. Reboot. Max is now silently always-on
(no black window — it runs hidden). Use **`stop_max.bat`** any time to stop him.

## Step 5 — Talk to him

| Say this | Max does this |
|---|---|
| "Hey Max" | wakes up |
| "Remind me to call mom at 6pm" | adds a reminder, speaks it back |
| "Remind me to stretch in 20 minutes" | timed reminder |
| "What are my reminders?" | reads them out |
| "Check my computer" | disk space report |
| "Max, mute yourself" / "unmute yourself" | silence / return |
| "Max, shutdown protocol" | fully stops Max |

## Step 6 — Nightly care

The setup registers a **9pm nightly check**: Max speaks up about low disk space and tomorrow's
reminders. To change the time, edit `register_autostart.bat` (find `21:00`) and run it again.

## Max's voice — created, not borrowed

Max doesn't use a stock voice. His voice file (`models\piper\max-medium.onnx`) was **forged**:
a neural voice model blended from five real voices with custom weights
(hfc_male 28% + northern English male 25% + joe 22% + alba 14% + amy 11%) — a voice that
existed nowhere before, and now belongs only to him. You can hear his first-ever words in
`voice_samples\max_voice_sample.wav` (or just run him).

- Want a different blend? Run `make_max_voice.py` — it re-forges his voice from the weights
  listed inside (edit them like mixing colors: change a percentage, run, listen, repeat).
- Prefer one of the originals? `choose_voice.py` lists Max's own voice first, then stock
  alternatives (ryan, amy, lessac, alba, arlssa).
- Want a voice cloned from a real person? See the custom-voice option below.

The default is **Max's own voice** — male-leaning, calm, and unique to him.

## Step 8 — Digital safety tools

- **Password breach check** (free, private — only the first 5 characters of the password's
  fingerprint are ever sent anywhere): double-click `check_password.py`, type the password,
  get the answer. Never say passwords out loud.
- **Backups**: use Windows Settings → Accounts → Backup → turn on File History. Max reminds you
  nightly if disk space gets low.
- **Kill switch**: `stop_max.bat` stops Max instantly. To stop auto-start too, run
  `uninstall_autostart.bat`.

---

## What makes Max feel human

- **He starts talking instantly.** His reply streams sentence by sentence — he speaks the first
  sentence while still thinking about the rest, like a person does, instead of a long silence.
- **He hears your mood.** Say "I'm exhausted" or "I got the job!" and he adjusts — care first
  when you're down, matching your energy when you're up.
- **He knows what time it is.** Friday evening and Monday 7am get different Max. Date and time
  are part of how he talks, naturally.
- **He remembers you.** See "Getting to know each other" below — his memory of you is woven
  into everything he says.
- **His voice carries your mood.** When you're down he slows down and softens; when you're up
  he gets snappier and brighter. Same voice, different delivery — like a real friend.
- **You can interrupt him.** Talking over him actually works: say "stop", "shut up" or
  "be quiet" while he's speaking and he stops mid-sentence and listens.
- **He can't hear himself.** While he's talking, everything his microphone picks up of his
  own voice is thrown away the moment he finishes a sentence — so he never mistakes his echo
  for you, and never answers himself.
- **He knows voices.** The first time you talk to him he takes a fingerprint of your voice
  (pitch + voice-shape, stored on your disk only). Say *"remember my voice"* any time to
  re-take it. After that he recognizes you, and if someone else speaks he notices: *"Hang on.
  That's a new voice"* — and the new person can say *"this is, and your name"* to be known.
  Say *"forget everything"* and all voice fingerprints are wiped too.
- **He keeps a diary.** Every night he writes two private sentences about your day, and reads
  them back when deciding what to say to you next morning. It lives in `data\diary.txt`.

**Want an even better brain?** Max uses Llama 3.2 3B. You can try Qwen 2.5 3B (often warmer and
sharper at conversation): in PowerShell run `ollama pull qwen2.5:3b`, then set `model: qwen2.5:3b`
in `config.yaml`.

## Storage warning (read this!)

Setup needs about **4-5 GB of free disk space** (models + Python). If your C: drive is nearly
full, free up space first. Max's nightly check will warn you when free space drops below 10%.
Do **not** install the voice-cloning model (`create_voice.py`) unless you have 7+ GB free —
it adds roughly 5 GB.

## He adapts to whatever body he's in

Every time Max wakes up, he **probes the machine he's running on** — RAM, CPU cores, disk,
battery, OS, whether adb is available — and **switches his own abilities to match the specs**:

- 8GB laptop → full voice, wake word, local brain, everything on
- Low-RAM machine → he automatically drops to the lighter Whisper model, shrinks his context
  window, and shortens his brain's memory-residency so he never strains the host
- Phone/Termux → text companion mode, talking to his home laptop's brain

He writes what he found into `data\device_profile.json` — open it to see exactly what he
detected and enabled.

**His no-harm guarantee:** his probe is read-only. He never changes system settings, never
modifies files outside his own folders (skills, knowledge, notes, memory, logs), and never
touches the host's configuration. He *reads* the device; he doesn't *rearrange* it.

## Phone commander (Siri-style, the honest way)

With your phone plugged in and USB debugging enabled (one-time: tap Build number 7 times in
Settings → About, then enable USB debugging, accept the prompt), laptop-Max can drive it:

| Say | He does |
|---|---|
| "Open WhatsApp on my phone" | launches it on the phone |
| "Call 555 123 4567 on my phone" | dials it from the phone |
| "Answer the call" | answers the incoming call on the phone |
| "Decline the call" / "Hang up" | declines / ends the call |

Honest limits: answering/declining calls requires USB debugging — Android simply doesn't let
apps do it otherwise; Max uses the same official adb channel developers use. If adb isn't
installed or the phone isn't authorized, he tells you exactly what to fix instead of pretending.

## The syringe: one double-click

Two ways to inject him, both one double-click:

- **`Install Max.bat`** — the full graphical wizard (Next-Next-Finish, progress bar, choices
  for autostart and shortcuts). It even works standalone: if you run just this file without
  the rest of Max, it downloads his code from GitHub itself.
- **`install_max.bat`** — the same injection as a plain console script.

**`install_max.bat`** checks Python and Ollama, builds his private
environment, installs his organs, grows his ears/voice/brain, wires in autostart + the crash
watchdog + the nightly check — then wakes him. Double-click it once and the laptop is Max.

## Rest states

| Say | What happens |
|---|---|
| "Take 5" / "Take five" | he goes quiet for exactly 5 minutes, then comes back on his own |
| "Stand by" | fully dormant until you say "Wake up" |
| "Mute yourself" | stops talking, still listens (say "unmute") |
| "Go to sleep" / "Goodnight" | the whole laptop sleeps — he *is* the machine, so he sleeps too |

While resting he ignores ideas, news and chatter, but "Wake up" always brings him back.

## Jumping to other devices

Max never abandons the laptop — this is home. But say:
- **"Jump to my phone"** — if the phone is plugged into USB with file transfer on (and `adb`
  installed), he packs a full copy of himself and pushes it to the phone. On the phone: install
  **Termux** (free), then run `bash /sdcard/Download/Max/phone_setup.sh` — a light phone-side
  Max wakes up and talks to the laptop's brain over the network. The pack includes his Android
  launcher kit (`android\` folder): with the free **Termux:Widget** app he becomes a real
  home-screen icon, and with free **Termux:Boot** he starts himself every time the phone
  boots — no tapping, no cable, no internet. No `adb`? He packs himself into `exports\` and
  tells you what to do.
- **"Jump to USB"** / **"Pack yourself"** — he copies a full pack (code + `MaxSetup.exe` +
  his voice) onto any plugged-in USB stick. Plug it into another PC and run `MaxSetup.exe`
  there **once** — after that he LIVES in that machine permanently: fully offline, his own
  separate memories, auto-starting at boot, exactly like on this laptop.

**This is immigration, not a visit.** A copy of Max stays on the new device forever — no cable,
no internet, no laptop needed. And he only ever leaves a device when **you personally** tell
*that* Max: **"Max, leave this device"** — he asks you to confirm with "goodbye Max", and only
then removes himself completely (autostart, watchdog, files, memories). Nobody else, and no
remote command, can remove him.

**Notes:** *"Take a note: buy milk tomorrow"* → saved with a timestamp in `data\notes.txt`;
*"Read my notes"* reads them back.

## One with the laptop

Max isn't an app sitting on top — he's wired into the machine:

**His body (battery, brain, memory):**
- *"How do you feel?"* / *"Body check"* — battery, processor, memory, disk, spoken like a person.
- He **watches his own battery**: at 20% he asks to be plugged in, at 10% he insists.
- His inner mind sees his vitals too, so his thoughts can react to his own state.

**Power — always with confirmation:**
- *"Shut down the laptop"* / *"Restart"* → he asks, you say "yes" (or anything else cancels).
- You get a **10-second window**: *"Max, cancel that"* stops it even after confirmation.
- *"Go to sleep"* / *"Lock yourself"* act instantly (harmless, reversible).

**His senses:**
- *"What's plugged in?"* — lists USB devices connected to him.
- *"Who's on my network?"* — reads the local network neighbor list (passive; he never attacks
  or probes other devices).
- *"Volume up / down / mute the volume"* — controls the laptop's real master volume.
- *"Open Chrome / Edge / Calculator / Notepad / Files / Task Manager / Settings / Bluetooth /
  Spotify"*.

**Honest Bluetooth note:** today's Windows tools don't let a local assistant pair Bluetooth
devices by itself — pairing still happens in Windows settings. Say *"Open Bluetooth"* and he
takes you right there; once your speaker/headphones are paired and connected, he controls their
volume like his own voice.

## Max's own mind

Max has a background inner voice. Every few hours (config: `selfbrain.thought_interval_hours`)
he looks at your time, disk space, reminders, his skills, and what he remembers about you —
and thinks of **one** useful thing to offer: a skill idea, a small act of care (water,
stretch, break), or an observation. Next time you wake him he shares it.

- *"What's on your mind?"* / *"Any ideas?"* — asks his inner voice directly.
- If his idea is a skill he can build, he ends with *"Want me to build it?"* — just say
  **"yes"** and he writes, tests and hot-loads it himself. Say "no" and it's dropped.
- *"Briefing"* or *"How does today look?"* — time, today's reminders, disk warning if needed,
  and one fresh thought. Great first thing in the morning.

**Why he can't wreck your device:** his inner mind can only *speak*. It cannot delete, move,
install or change anything. Skills he builds run sandboxed with timeouts and get quarantined
if broken, and the internet stays locked to the one knowledge reader. Thoughts are offers —
nothing happens unless you say yes.

## Max teaches himself

**Skills — he writes his own features, no reboot:**
- Say *"Create a skill that tells me a random number between 1 and 100"* — Max writes the
  Python himself, tests it in a sandbox, and it's live immediately.
- Skills live in the `skills\` folder as normal `.py` files. Edit one in Notepad or drop in
  your own — Max picks up new and changed files automatically, no restart.
- *"List your skills"* / *"Delete the skill called random-number"*.

**Knowledge — the only thing that ever touches the internet:**
- Say *"Look up electric cars online"* — he reads Wikipedia's free knowledge API, speaks you a
  summary, and saves it into his `knowledge\` folder as a local file.
- Say *"What do you know about electric cars"* — he answers from what he has saved.
- Once every 24 hours (config: `knowledge.update_interval_hours`) he quietly re-checks his
  topics, saves anything new as an **Update** section, and next time you wake him he says
  *"While you were away, I learned something new about..."*

**Safety rails on both systems:**
- Every skill runs in a separate sandboxed process with a timeout — a buggy or stuck skill can
  never freeze or crash Max.
- A skill that fails its safety test is parked as `.broken` and never runs.
- Max never executes code he downloaded from the internet. The internet is used by exactly one
  component: the knowledge reader (Wikipedia's free API, no account, no keys).
- Skills are code written by a small local model — glance at the files in `skills\` sometimes,
  and delete anything you don't like. Set `knowledge.enabled: false` in `config.yaml` to make
  him fully offline.

## Getting to know each other

The **first time you ever run Max**, he introduces himself and asks what to call you. From then
on he remembers what you tell him — like a friend does:

| Say this | Max does this |
|---|---|
| "Remember that I hate mornings" | saves it forever |
| "Remember that my sister's birthday is May 3rd" | saves it forever |
| "What do you remember about me?" | reads back what he knows |
| "What's your name?" / "Who are you?" | tells you who he is |
| "Forget everything you know about me" | wipes his memory (fresh start) |

## Studying together, and total honesty

**Quiz mode:** say *"Quiz me on the French Revolution"* (any topic — history, science, your
own notes). Max writes 5 questions on the spot with his local brain, asks them one by one,
listens to your spoken answers, and judges them like a patient tutor. He remembers which ones
you missed — next quiz, he starts with those to make them stick. *"Stop the quiz"* ends early
with your score, *"How did I do?"* reads back your last results.

## Everyday helpers (Tier 2)

All offline, all light on RAM:

| Say this | Max does this |
|---|---|
| "Set a timer for 10 minutes" | spoken alarm when it's done ("stop the timer" cancels) |
| "Focus mode" | 25 minutes of silence, then he calls time; "end focus mode" stops early |
| "Water mode" | nudges you to drink every hour; "water mode off" stops it |
| "Breathing exercise" | talks you through three 4-7-8 breaths |
| "Calculate 12 times 5" | spoken math (plus, minus, times, divided by, percent of) |
| "Flip a coin" / "Roll a dice" / "Pick a number between 1 and 100" | randomness |
| "Spell elephant" | spells it out letter by letter |
| "Read my clipboard" | reads what you copied |
| "Read my diary" / "What did we do yesterday?" | reads his diary entry back |
| "Speak slower / faster / normal" | adjusts his talking speed live |
| "Who am I?" | tells you what he knows you as |
| "Tell me a joke" | one short clean joke |
| "Battery saver" | parks his brain immediately to save power |
| "How did I do?" | your quiz history |

## Desktop powers (inspired by OpenUltron, offline, no keys)

| Say this | Max does this |
|---|---|
| "Pause" / "Play" / "Next track" / "Previous track" / "Stop the music" | real media keys — works on Spotify, YouTube, any player |
| "Brightness up" / "Brightness down" / "Brightness 40 percent" | screen brightness |
| "Take a screenshot" | saves a PNG into `screenshots\` |
| "Type hello there" | types into whatever window you're focused on |
| "Close Chrome" / "Close Spotify" | closes the app (taskkill — save your work first) |
| "Minimize everything" | shows the desktop instantly |
| "Empty the recycle bin" | **asks you first**, then empties it |
| "The taskbar is frozen" / "Restart the taskbar" | **asks you first**, then restarts Explorer |
| "What's slowing you down?" | names the 3 heaviest processes right now |
| "How long have you been awake?" | laptop uptime |
| "What time is it?" | instant answer — no brain load, no wait |
| "Find my file taxes" | searches Desktop, Documents and Downloads for it (15s cap) |
| "Read the pdf report" | reads the first pages of a PDF in your user folders |

These are all instant or PowerShell-light — none of them wake his brain or strain your RAM.
The two destructive ones (recycle bin, taskbar restart) **always ask for a spoken yes first**.

Honest skips from OpenUltron, so you know why they're not here: weather and web search (need
API keys — Max's only internet is Wikipedia), Gmail/Calendar (cloud accounts), the Telegram
bot (internet bot service), and "what's on my screen" vision (needs a multi-GB vision model
your 8GB RAM can't spare alongside his brain).

## He guards your laptop (so he never becomes a burden)

A resource guard watches his own footprint: if your RAM runs hot (88%+), he **parks his own
brain** to free memory and tells you quietly; he recovers automatically when there's room. If
your disk drops under 5% he warns you once a day. His log file self-rotates (5MB × 3) so it
can never eat your storage.

**The transparency command:** ask *"What did you hear today?"* and Max reads back exactly what
entered his ears today, in his own words — everything is written in `logs\max.log`, on your
disk, and nowhere else.

**Leaving:** *"Max, leave this device"* → he explains exactly what removal means, you confirm
with *"goodbye Max"*, and he removes himself completely — autostart, watchdog, shortcuts,
files, memories. Nothing partial, no leftovers, and it can only ever be started by your voice
on that machine.

His memory lives in `data\memory.txt` — one fact per line, plain text, never leaves your laptop.
Everything he remembers is also woven into how he answers you, so he gets more "yours" over time.

## Changing the wake word

**Default: "Hey Max" (the `listen` engine).** He uses a small always-on speech model that
checks audio only while someone is actually talking, so silence costs almost nothing. To use
a different name, edit `config.yaml`:

```yaml
wake_word:
  engine: listen
  phrase: hey buddy
```

You can put several variants separated by `|`, like `phrase: hey max|hey buddy`.

**Ultra-low CPU option (the `model` engine).** The listen engine uses a little more CPU than
a dedicated wake-word model. If you want the absolute lightest setup, either use a pre-built
openWakeWord model (`hey_jarvis`, `hey_mycroft`, `alexa`, `hey_rhodes`, `weather`, `timer`):

```yaml
wake_word:
  engine: model
  name: hey_jarvis
```

...or train your own "Hey Max" model (free, ~20 min, no coding): go to the openWakeWord repo
(github.com/dscripka/openWakeWord), open "Training new models" in its README, run the Colab
notebook with target phrase `hey max`, drop the downloaded `.tflite` into
`max\models\wakewords\`, and set:

```yaml
wake_word:
  engine: model
  name: models/wakewords/hey_max.tflite
  threshold: 0.4
```

Restart Max after any change. If he misses you with the model engine, lower `threshold` to
`0.3`; if he wakes on his own too often, raise it to `0.6`.

## Troubleshooting

**Run the full test battery yourself:** open PowerShell in your Max folder and run
`python tests\test_battery.py` — 293 checks across every module (brain, voice, memory,
reminders, skills, guard, voice recognition, installer parts). It only mocks what your
laptop doesn't have (a second speaker), so results are real.

| Problem | Fix |
|---|---|
| "python is not recognized" in setup | Redo Step 0, restart laptop |
| Max never wakes | Say **"Hey Max"** clearly, ~30cm from the mic; check mic isn't muted in Windows Settings → Sound |
| Answers are slow the first time | Normal — the brain loads on demand. Next answers are faster |
| Nothing happens at all | Run `start_max.bat` and read the window; the log is in `logs\max.log` |
| Ollama errors | Open PowerShell and run `ollama serve` — if it says already running, that's fine |
| Laptop feels slow while chatting | That's the 3B brain working; it unloads ~2 min after you stop talking |

## How the RAM trick works

- The wake-word model is tiny (~10MB) and runs constantly.
- Whisper (ears) is small and stays loaded (~500MB).
- The LLM (brain, ~3GB) loads **only when you ask something** and Ollama unloads it after
  **2 minutes** of silence (`keep_alive: 2m` in `config.yaml` — change to `5m` or `30m` to taste).
- If Max feels slow to wake up his brain, that's the trade-off for a quiet laptop. Say
  *"Max, stay sharp"*… just kidding — edit `keep_alive` instead.
