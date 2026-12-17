# Work packs — Heka dressed for the job

The engine is one brain. A **work pack** is what makes it a natural at a
specific workplace: the same voice, the same offline core, plus the files
and intents of one trade. Heka becomes what the room needs.

A pack needs no new code when it is file-shaped: drop the files next to
`heka.exe` and the brain is told they exist.

## The pharmacy pack (example, shipping in v1.2)

Drop `stock.csv` next to the exe:

```
Paracetamol 500mg,12,5
Ventolin inhaler,3,5
Amoxicillin 500mg,0,4
```

Each line: `name,quantity,minimum`. From that moment the brain is told it
is the inventory keeper, and the staff can say:

| Spoken | Heka does |
|---|---|
| "Is Ventolin available?" | speaks the quantity, or "finished" |
| "What is running low?" | speaks every item at/below its minimum |
| "Make the order list" | writes `order_YYYY-MM-DD.txt` with everything low + its minimum, and **speaks a reminder that a human approves and sends it** |

### The two walls (non-negotiable)

1. **Heka never sends an order or contacts a supplier by itself.** It
   prepares the list; a human approves and sends it. An AI that spends
   money alone is a liability, not a feature.
2. **The stock list holds products and quantities only — never patient
   information.** Prescriptions and purchase histories stay outside Heka.

### The road beyond v1.2 (not built yet — do not sell it as existing)

- **Direct pharmacy-software integration** — reading the real inventory
  from the shop's own management program (per-program work; several
  Egyptian pharmacy programs exist, each needs its own connector).
- **Barcode/camera** — scan a box to check stock. Realistic via the phone
  window, later.
- **Auto-send of orders** — only ever with explicit human approval per
  order, and only through a channel the pharmacy already uses (e.g. a
  drafted WhatsApp message).

## Other packs the same shape can carry

Any trade that is "things with counts, minimums, and a supplier":

- hardware stores, electrical shops, sanita/building material shops
- kitchens (ingredients and minimums)
- stationery shops, print houses (paper and toner)
- car spare-parts shops

## Why packs matter for selling

The engine is sold once; **the pack is the service**. Setup per client =
inventory typed in, files placed, staff taught to speak. That setup is
billable every time, and it is the part no download can copy.
