# Heka for shift teams

Heka v1.2 adds the **shift organizer**: the part that makes Heka a work
tool for any business where a team works in shifts and information has to
survive the shift change.

## What the staff get (voice only, no keyboard, no training)

| Spoken request | What Heka does |
|---|---|
| "Note this: ..." | saves a timestamped note (`heka_notes.txt`) |
| "Read my notes" | speaks the last notes back |
| "Add a task: ..." | adds to the shared list (`heka_tasks.txt`) |
| "Read my tasks" | speaks the open tasks, numbered |
| "Task two is done" | crosses it off |
| "Remind me in ten minutes to ..." | Heka speaks the reminder when time is up — even mid-shift, without anyone talking to it first |
| "Add to the handover: ..." | appends to today's handover file (`handover_YYYY-MM-DD.txt`) |
| "Read the handover" | speaks today's handover for the next shift |

## The rules that make it sellable

- **100% offline.** No internet, no accounts, no subscriptions, no telemetry.
  Every word the staff say stays on the machine it was said next to.
- **Plain text files, next to the exe.** The business owns its data. Copy
  them, back them up, delete them — no database, no lock-in.
- **Nothing medical.** Heka is explicitly instructed never to store patient
  information, diagnoses, or medications. It organizes staff work, not
  patient care. This is a hard line, and every buyer-facing document repeats
  it.

## The digital employee (how it is pitched)

Heka is not sold as software. It is sold as **hiring a digital employee**:

| A human employee | Heka |
|---|---|
| First day: meets the team | Naming ritual: the boss gives it its name, it picks its own voice |
| Job description | The work pack (pharmacy, kitchen, security...) |
| Learns the shift | Handover files — reads what happened before it |
| Asks the boss before spending money | Prepares the order; a human approves and sends |
| Forgets after a bad day | Every note, task and reminder stays in its files |
| Monthly salary, insurance, days off | One-time price. No subscription. No days off |
| Needs a desk and a computer | Needs one machine — everything else reaches it over the shop's Wi-Fi |

**No wires anywhere.** The staff talk to it by voice. The boss checks its
work from any phone on the same Wi-Fi (the board). Setup is remote or
one download — no USB sticks, no cables, no visiting card needed. The
employee simply *works in the building*, like everyone else.

### The board wears the client's clothes (white-label)

Drop `brand.ini` next to the exe and the board becomes *that place's own*:

```
name=El Amal Pharmacy
color=#2E7D32
logo=logo.png
```

- `name` — the board's title (default: Heka)
- `color` — the accent color, one hex code (default: Heka gold)
- `logo` — a logo file (png/jpg/svg/gif/ico/webp) shown at the top

One logo upload re-dresses the whole board for that industry or place.
No rebuild, no code — files only.

### Every worker gets their own door (no typing)

The owner sends each worker one link: `http://<pc>:8318/?who=Ahmed`.
Ahmed's board shows his name, and every task he ticks is recorded as
"(by Ahmed)" in the task file. The supervisor sees **who did what** —
without anyone typing a single word. The voice stays the only way to add
work; the board reads and ticks.

### The app question, answered honestly

The workers' app **is the browser** — every phone already has it, and
"Add to Home Screen" puts the board on the phone like any app icon. A
native Android APK stays on the roadmap (v2.0) and is not promised before
it exists.

## Who it fits

Any shift-based workplace with busy hands: pharmacies, restaurants, hotel
front desks, security firms (paper logbooks → spoken handover), workshops,
small clinics (staff organization only). Hospitals are a future market and
come after real references exist — see `docs/SELLING.md`.

## How it is sold

One-time license per machine, install included, no subscription. The buyer
owns the files. Remote install takes about 30 minutes.
