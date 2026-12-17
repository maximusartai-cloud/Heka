# Work packs — Heka dressed for the job

The engine is one brain. A **work pack** is what makes it a natural at a
specific workplace: the same voice, the same offline core, plus the files
and habits of one trade. Heka becomes what the room needs.

A pack needs no new code: every pack below runs on the five primitives the
engine already has —

| Primitive | File | Spoken |
|---|---|---|
| Notes | `heka_notes.txt` | "take a note: ..." / "read my notes" |
| Tasks | `heka_tasks.txt` | "add a task: ..." / "read my tasks" / "task two is done" |
| Reminders | `heka_reminders.txt` | "remind me in ten minutes to ..." (up to 7 days) |
| Handover | `handover_YYYY-MM-DD.txt` | "add to the handover: ..." / "read the handover" |
| Inventory | `stock.csv` (name,quantity,minimum) | "is X available?" / "what is running low?" / "make the order list" |

The pack = which files are filled, what the lines mean in that trade, and
how the staff are taught to talk. Setup per client is billable every time.

---

## 1. Pharmacy pack

`stock.csv` = medicines with minimums. See the full example in the section
below ("The inventory pack").

**Spoken:** "Is Ventolin available?" / "What is running low?" / "Make the
order list."
**Walls:** Heka never sends an order — a human approves and sends. Stock
holds products and quantities only, never patient information.

---

## 2. Restaurant / kitchen pack

- `stock.csv` = ingredients: `Rice,25,10`, `Chicken breast,8,15`
- `heka_tasks.txt` = the prep list ("add a task: cut onions for the soup")
- `handover_...` = kitchen-to-kitchen shift log ("add to the handover:
  grill 2 burns uneven, tell the morning shift")
- reminders = the clock of the kitchen ("remind me in 20 minutes to check
  the oven", "remind me in 45 to drop the fries")

**Spoken:** "Is rice available?" / "What is running low?" / "Make the order
list" → the supplier order for the morning.
**Wall:** quantities of food only; nothing about staff health or personal
matters goes in the files.

---

## 3. Security / guarding company pack

The paper logbook, spoken. This is the pack where the handover file IS the
product.

- `handover_...` = the shift logbook ("add to the handover: gate 3 light is
  out", "read the handover" at shift start)
- `heka_notes.txt` = incident notes with time stamps ("take a note: unknown
  car parked by the side gate 20:40")
- reminders = patrol discipline ("remind me in 30 to check the warehouse
  door")
- `heka_tasks.txt` = supervisor instructions ("add a task: check the fire
  extinguisher in the east hall")

**Wall:** incident notes describe events, not people's private data — no
names of residents/employees in notes unless the client explicitly owns
that data and asks in writing.

---

## 4. Workshop / garage pack

- `stock.csv` = spare parts: `Oil filter Toyota,6,4`, `Brake pads,2,6`
- `heka_tasks.txt` = the cars waiting ("add a task: white van — change
  front pads")
- `heka_notes.txt` = job notes ("take a note: the van's AC makes noise on
  cold start")
- `handover_...` = what the morning crew leaves for the evening crew
- reminders = "remind me in an hour to call about the paint"

**Spoken:** "Is there an oil filter for Toyota?" / "What is running low?" /
"Make the order list" → parts order.
**Wall:** cars and parts only; customer phone numbers stay in the shop's
own register, not in Heka's files.

---

## 5. Hotel / front desk pack

- `handover_...` = the front-desk shift log ("add to the handover: room 204
  pays cash tomorrow", "read the handover")
- `heka_tasks.txt` = housekeeping notes ("add a task: room 310 extra
  towels")
- reminders = the clock of the desk ("remind me in 40 minutes to prepare
  the taxi for the guest in 12", "remind me tomorrow at 10 to call the
  laundry")
- `stock.csv` = minibar and supplies: `Water bottles,24,12`

**Wall:** desk notes reference rooms and times, not guest identities — no
guest names, no guest documents, ever.

---

## 6. Tutoring center pack

- `heka_tasks.txt` = the day's work ("add a task: print 30 math exams")
- reminders = the parents' clock ("remind me in an hour to call Sondos's
  father", "remind me tomorrow at 6 to open the hall")
- `heka_notes.txt` = the day's record ("take a note: the 4 o'clock group
  finished lesson 12")
- `handover_...` = teacher-to-teacher log between the two daily shifts

**Wall:** notes may reference payment status and lesson progress (business
records the center owns), but grades and personal remarks about students
stay out of Heka's files.

---

## The inventory pack (file reference for packs 1, 2, 4, 5)

Drop `stock.csv` next to the exe:

```
Paracetamol 500mg,12,5
Ventolin inhaler,3,5
Amoxicillin 500mg,0,4
```

Each line: `name,quantity,minimum`. The brain is told it is the inventory
keeper the moment the file exists. "Make the order list" writes
`order_YYYY-MM-DD.txt` with every item at/below its minimum and **speaks a
reminder that a human approves and sends it** — Heka never orders alone.

---

## The two universal walls (every pack, no exceptions)

1. **Heka never sends, orders, or contacts anyone by itself.** It prepares;
   a human approves. An AI that spends money alone is a liability, not a
   feature.
2. **People's private data stays out.** Patients, guests, residents —
   whatever the trade calls them, Heka's files hold work, not persons.

## Road (not built yet — never sold as existing)

- **Direct software integration** — reading real inventory from each
  trade's own management program (per-program connectors).
- **Barcode/camera** — scan a box, get stock. Realistic through the phone
  window, later.
- **The LAN window** — the board (tasks, handover, stock) visible from any
  phone on the shop's own Wi-Fi. One brain, many windows.

## Why packs matter for selling

The engine is sold once; **the pack is the service**. Setup per client =
files typed in, staff taught to speak. That is billable every time, and it
is the part no download can copy.
