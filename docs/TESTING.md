# Heka — Test Protocol

How every version is proven before it ships. Nothing merges with an unchecked box
on the current version.

## Automated (GitHub Actions — set up in v1.1)

- [ ] Compiles clean: Windows (MSVC), Linux (GCC), macOS (Clang)
- [ ] Zero warnings with warnings-as-errors on

## Manual — Windows (run on real hardware before release)

### A. First contact (ALL SPOKEN — no typing anywhere)
- [ ] Fresh machine state (no `soul.ini`): app SPEAKS "I have no name" and asks for a name
- [ ] Spoken name → confirmation question spoken → "yes" accepted, "no" re-asks
- [ ] Empty/noise answers are rejected gracefully (up to 3 tries, then it announces it stays unnamed)
- [ ] Persona by voice: "butler", "friend", "quiet" each produce the matching tone
- [ ] Autostart asked by voice; spoken **no** → NO registry entry
      (`reg query HKCU\Software\Microsoft\Windows\CurrentVersion\Run /v Heka` → not found)
- [ ] Spoken **yes** creates the entry; saying "stop waking up with my PC" later removes it

### B. DNA fit (spoken)
- [ ] "Scan yourself" → spoken report of cores, RAM, disk, battery, truthful vs Task Manager
- [ ] 16 GB+ machine → qwen3-8b; 6–15 GB → qwen3-4b; <6 GB → llama-1b
- [ ] "Which brain do you run?" → spoken model report matching the spoken body report

### C. Conversation (voice in, voice out)
- [ ] English speech → spoken English answer, correct persona tone
- [ ] Egyptian Arabic speech → Egyptian colloquial back, Arabic voice (not فصحى)
- [ ] Mixed speech → natural mixed reply
- [ ] Replies are SHORT (spoken style) — no lists read aloud, no markdown spoken
- [ ] First reply after cold start may take ~1 min (brain loading) — later replies fast
- [ ] Beeps mark start and end of the listening window; no listening happens otherwise

### D. Survival
- [ ] `taskkill /F /IM llama-server.exe` → assistant recovers within ~30 s, says brain is rejoining
- [ ] Extreme memory load (open 20 Chrome tabs) → context sheds instead of crashing
- [ ] Spoken "goodbye" → it hides to tray; Ctrl+Alt+J brings it back; tray Exit ends the process
- [ ] Microphone absent/disabled → it SAYS the mic did not open; no crash, no console

### E. Offline proof
- [ ] Disconnect internet → hearing, thinking and speaking all still work; nothing complains about connectivity

### F. Uninstall / clean exit
- [ ] Tray Exit → `llama-server.exe` no longer in Task Manager
- [ ] Deleting the install folder leaves zero traces outside it (plus the registry entry, removed if autostart was on)

## Regression rule

Any bug found after release gets a test bullet here in the *next* version's
section before its fix ships.
