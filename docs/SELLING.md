# Selling Heka — the honest version

This document exists so nobody sells Heka as something it is not.
A buyer who discovers an overclaim becomes a refund, a bad review, or a
lawsuit. A buyer who is told exactly what they get becomes a reference.

## What Heka is today (v1.1.0, verified against the code)

| Capability | Status |
|---|---|
| Fully offline voice assistant (ears → brain → mouth, zero internet, zero API keys) | ✅ works |
| Speaks ~19 languages, answers in the language spoken | ✅ works |
| Egyptian Arabic and casual/formal register | ✅ works |
| Hardware self-detection, model fits the device | ✅ works |
| Persona (butler/friend/quiet), renaming, voice banks | ✅ works |
| Voice-only control (no keyboard), autostart, tray | ✅ works |
| Reminders, timers, calendar, notes, files, email | ❌ does not exist yet |
| Multi-device sync (phone ↔ laptop) | ❌ does not exist yet |

So the honest product today is: **a private, offline, multilingual voice
companion that knows its device**. It is impressive and real. It is not yet
an office organizer.

## What a hospital actually requires (be honest with yourself)

Hospitals and big companies do not buy software the way a person buys an app.
Before any hospital says yes, someone must provide:

1. **A legal entity** — a registered business that can sign a contract and
   issue an invoice. An anonymous GitHub account cannot sign anything.
2. **Liability** — if the software misbehaves, someone must be legally
   responsible. No entity, no deal.
3. **A privacy/Security review** — for hospitals this is heavy (patient data
   rules, HIPAA or local equivalent). Heka's *design* (fully offline, no
   cloud, no telemetry) is genuinely a strong answer here — but it must be
   documented and demonstrated, not just claimed.
4. **Support** — a phone number or email that answers when something breaks.
5. **A pilot** — no hospital buys 50 licenses first. They try 1 machine for
   2–4 weeks.

None of these are technical. All of them are required. **Selling to a
hospital as an anonymous stranger will be read as a scam or phishing attempt
— hospital staff are literally trained to treat unknown contact as an
attack.** Anonymity and enterprise trust are opposites. What is fine, and
normal, is doing business under a **brand name** instead of a personal one —
many companies work this way — but contracts and payments still need a real
legal identity behind the brand.

## Hard line that must never be crossed

Heka is **not a medical device** and must never touch patient data.
Every hospital-facing document must state this. If a hospital wants Heka to
handle patient information, the answer today is **no** — and that answer
protects Joseph legally.

## The realistic path (recommended order)

1. **Individuals & small businesses** — the only market v1.1.0 is ready for.
   A private offline assistant is valuable to: people who dictate a lot,
   multilingual families, small shops that want a receptionist screen
   *(needs the organizer features first — see roadmap below)*, privacy-minded
   professionals (lawyers, journalists).
2. **v1.2 — the "office" release** (what unlocks small-company sales):
   - voice reminders and timers ("remind me at 5 to call the supplier")
   - voice notes saved to a folder as text files
   - appointment list ("what do I have tomorrow")
   These are small, offline, and local — no patient data involved.
3. **v2 — the pilot version**: the v1.2 features plus a one-page security
   sheet (what Heka stores, where, what leaves the machine = nothing),
   an uninstaller, and a written support contact.
4. **Then** approach a small clinic or office with a free 2-week pilot on one
   machine. Hospitals come last, after there are 3–5 reference customers.

## Money path for an 18-year-old in Egypt (no bank account)

- **Payoneer** works in Egypt, can be opened at 18 with a national ID, and
  receives payments from foreign clients (Gumroad, Upwork, direct).
  Payoneer balances can be withdrawn to a Fawry-linked arrangement or used
  with the Payoneer card.
- Gumroad/Lemon Squeezy can sell a downloadable product to individuals and
  pay out to Payoneer. This is the cleanest first sales channel: no company
  registration needed for small volumes, the platform handles receipts.
- When volume justifies it, register a sole proprietorship — then contracts
  with companies become possible.

## Pricing sanity (individuals)

Offline assistant, one-time license, no subscription: **$15–$40** one-time,
or $5/month. Companies: per-machine, 3–5× the individual price, pilot free.
Do not price at "$200 premium" until support and the organizer features
exist; a low first price with few customers builds references, references
build the real price.
