# Heka first real-world test — the 10-minute checklist

Run this on the real laptop, with a real microphone, after the Heka setup
program (v1.3.0) has finished. For every step write down: what you SAID,
what Heka DID, and what the file shows. Report every failure, even a small
one. Do not fix anything during the test.

## Before you start

1. Unpack `Heka-Windows.zip` from the latest GitHub release (it contains
   `heka.exe` and `heka-setup.exe` — keep them in the same folder).
2. Run `heka-setup.exe`, press **INSTALL**, and wait for the bar to reach
   the end. It downloads everything once (ears, mouth, voices, brain) —
   after this, Heka never needs the internet again.
3. Press **LAUNCH HEKA** (or the new desktop shortcut).
4. The naming ritual starts **by itself** — just speak: give him a name,
   confirm it, pick a tone, decide autostart. No clicks, no typing.

## A. Boot and identity

| # | Do | Expect |
|---|---|---|
| A1 | Look at the system tray | Heka icon, tooltip shows its name |
| A2 | Say his name out loud (the wake word) | the conversation starts by itself: beep, ~7 s listening, spoken answer. The TALK button does the same thing as a backup |
| A3 | Say "help" | it lists abilities **including the work commands** (notes, tasks, reminders, handover) |

## B. Old abilities still work

| # | Say | Expect |
|---|---|---|
| B1 | "scan yourself" | speaks the hardware report |
| B2 | "which brain do you run" | speaks model + depth |
| B3 | "talk formal" → then anything → "talk normal" | register switches and stays |
| B4 | "be more friendly" | tone changes |
| B5 | "wake up with my PC" then "stop doing that" | autostart toggles |

## C. The shift organizer (the new part)

| # | Say | Expect spoken | File to open after |
|---|---|---|---|
| C1 | "take a note: test note one" | "Noted." | `heka_notes.txt` has date, time, text |
| C2 | "read my notes" | speaks the note back | — |
| C3 | "add a task: call the supplier" | "On the list: ..." | `heka_tasks.txt` has `0\|...` |
| C4 | "read my tasks" | numbers the open tasks | — |
| C5 | "task one is done" | "Done." | the line now starts `1\|` |
| C6 | "remind me in one minute to check the oven" | repeats the reminder | `heka_reminders.txt` has a big number + text |
| C7 | wait 60-70 s, say nothing | **Heka speaks the reminder by itself**, tray balloon appears | the reminder file line is gone |
| C8 | "add to the handover: stock arrived" | "In the handover." | `handover_<today>.txt` exists with the line |
| C9 | "read the handover" | speaks today's handover | — |

## D. Arabic

| # | Say | Expect |
|---|---|---|
| D1 | "خد بالك: النهاردة الدفع النهاردة" (any real note) | "اتسجل"-style confirmation |
| D2 | "اقرالي الملاحظات" | speaks the Arabic note back |
| D3 | Open `heka_notes.txt` | Arabic text is readable, not garbage |

## E. Real-life stress

| # | Do | Expect |
|---|---|---|
| E1 | Say a command 3 times quickly | every turn answered |
| E2 | Same commands with a fan/TV on | note how often it mishears |
| E3 | Say his name (wake word) and stay silent | recovers politely, no crash |
| E4 | Start a conversation right when a reminder fires | no crash, no overlap garbage — note what you heard |
| E5 | Restart the PC (autostart on) | Heka is back in the tray |
| E6 | Task Manager: find `llama-server.exe` + `heka.exe` | write down RAM at idle |
| E7 | Talk near the PC for 2 minutes **without** saying his name | the ear must not wake by itself — note every false wake-up |

## F. The wireless board (phones on the same Wi-Fi)

| # | Do | Expect |
|---|---|---|
| F1 | On the PC run `ipconfig` and write down the IPv4 address (like 192.168.1.7) | — |
| F2 | On a phone connected to the **same Wi-Fi**, open `http://THAT-IP:8318` | the board: tasks, reminders, today's handover, last notes, running low |
| F3 | Add a task by voice on the PC, refresh the phone page | the task appears |
| F4 | Tap **done** on a task on the phone | it disappears; `heka_tasks.txt` shows `1\|` — same as voice "task one is done" |
| F5 | From a phone on a DIFFERENT network (mobile data) open the same address | must NOT load — the board answers only inside the building |
| F6 | Check Task Manager after 5 minutes of the board being open | RAM stable, no runaway growth |

## G. Money and the daily briefing

| # | Do | Expect |
|---|---|---|
| G1 | Say "we sold twenty" (or Arabic) | it READS BACK "Record 20 in for ...? Say yes or no" → say yes → "Recorded. 20 in." → say no → "Not recorded." |
| G2 | Say "we spent twelve on bags" | same confirmation dance; answer yes |
| G3 | Say "how much today" | speaks in/out/net/entries; check `money_2026-12.csv` matches |
| G4 | Say "give me the day" | one spoken briefing: tasks, money, low stock, reminders, handover |
| G5 | Restart Heka, look in the `backup\<today>\` folder | copies of notes, tasks, reminders, money CSV, stock, config are there |

## H. Waste tracking (Feature 001 — kitchen pack)

| # | Do | Expect |
|---|---|---|
| H1 | Say "record waste: two kilos of chicken because it spoiled" | read-back "2 kg of chicken wasted because of spoiled? Say yes..." → say yes → "Waste recorded." |
| H2 | Open `waste_log.csv` | chicken entry exists exactly once, with timestamp, unit, reason, shift |
| H3 | Say "record waste: one and a half kilos of tomatoes, spoiled" → YES | second entry appears |
| H4 | Say "what did we waste today?" | speaks both entries |
| H5 | Say "how much chicken did we waste this week?" | speaks 2 kg |
| H6 | Say "give me the waste report for this week" | totals per item + record count |
| H7 | Start a waste entry and say **NO** at the confirmation | "Nothing recorded." — nothing appended to the CSV |
| H8 | Open the board on the phone | Waste section shows today/week totals + the recent records, matching the CSV |
| H9 | Restart Heka | records still there; `backup\<date>\` now contains `waste_log.csv` |

## I. Batch 002 — branch, production, suppliers (the ONE big test)

| # | Do | Expect |
|---|---|---|
| I1 | Say "set up the branch, it's the main branch" | confirmation → "Recorded. This is branch ... identity BR-...." |
| I2 | Say "which branch is this" | speaks name + identity; survives restart |
| I3 | Say "record production: twenty pieces of shirts, good" | confirmation → "Production recorded." |
| I4 | Say "record production: two pieces of shirts, rejected" → YES | second record |
| I5 | Say "production today" | per-product totals + good/rejected counts |
| I6 | Say "which shift produced more this week" | shift totals + leader |
| I7 | Say "add supplier El Motaheda, they bring medicine" | confirmation → added with SUP-... id |
| I8 | Say "list suppliers" | the active ones spoken |
| I9 | Say "deactivate El Motaheda" → YES | deactivated; still in history file |
| I10 | Open `supplier_log.csv` | ADD + DEACTIVATE events, branch id in each row |
| I11 | Say "rename supplier El Motaheda to Motaheda Hurghada" → YES | update event; "list suppliers" shows new name |
| I12 | Open the board on the phone | Production + Suppliers sections appear, matching the CSVs, read-only |
| I13 | Restart Heka | all records + branch identity survive; `backup\<date>\` has branch_profile.csv, production_log.csv, supplier_log.csv |
| I14 | Say "branch status" | speaks record counts, "nothing is synced anywhere" |
| I15 | Full run with Wi-Fi off | everything above still works |

## J. Batch 003 — appointments, customers, weekly report

| # | Do | Expect |
|---|---|---|
| J1 | Say "add an appointment: meet the supplier, tomorrow at ten" | full read-back with the resolved DATE and time → YES → saved with APT-... id |
| J2 | Repeat J1 but say NO at the confirmation | "Nothing was saved." — CSV unchanged |
| J3 | Say "what is today" then "what is coming" | appointments in chronological order |
| J4 | Say "cancel the supplier meeting" → YES | status CANCELLED in file, history intact |
| J5 | Say "add customer Abu Omar, buys spare parts weekly" → YES | CUS-... id |
| J6 | Add → NO at confirmation | nothing saved |
| J7 | Say "rename customer Abu Omar to Omar" → YES; then "deactivate Omar" → YES | UPDATE + DEACTIVATE events, ID preserved |
| J8 | Say "list customers" | active only — deactivated excluded |
| J9 | Say "the weekly report" | tasks, money, waste, production, suppliers, customers, appointments — check two figures against the CSVs |
| J10 | Say "the weekly report for the previous week" | speaks previous Monday–Sunday |
| J11 | Say "weekly report custom from 2026-13-40 to 2026-12-01" | rejected as unclear — never guessed |
| J12 | Open the board | Appointments, Customers, and Weekly report sections visible, read-only |
| J13 | Restart Heka | appointments/customers survive; backup folder contains both new files |
| J14 | Full checklist run with Wi-Fi off | everything works |
| J15 | Open `appointments.csv` | new ADD/CANCEL/COMPLETE rows carry the branch ID (or `unknown` if no branch set up); any old rows still read correctly |

## Report back

For anything that failed: the exact words you said, what happened instead,
and (if a file is involved) what the file contains. Number it by the table
(C6 failed, D3 shows garbage, etc.).
