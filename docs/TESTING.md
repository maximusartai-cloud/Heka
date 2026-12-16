# Heka — Test Protocol

How every version is proven before it ships. Nothing merges with an unchecked box
on the current version.

## Automated (GitHub Actions — set up in v1.1)

- [ ] Compiles clean: Windows (MSVC), Linux (GCC), macOS (Clang)
- [ ] Zero warnings with warnings-as-errors on

## Manual — Windows (run on real hardware before release)

### A. First contact
- [ ] Fresh machine state (no `soul.ini`): app asks for a **name** — refuses empty
- [ ] Persona selection works (all three choices produce different tones)
- [ ] Autostart question asked; answering **no** results in NO registry entry
      (`reg query HKCU\Software\Microsoft\Windows\CurrentVersion\Run /v Heka` → not found)
- [ ] Answering **yes** creates the entry; `/autostart` toggles it off/on

### B. DNA fit
- [ ] `/scan` reports cores, RAM, disk, battery truthfully (verify against Task Manager)
- [ ] 16 GB+ machine → qwen3-8b; 6–15 GB → qwen3-4b; <6 GB → llama-1b
- [ ] `/brain` explains the current brain and matches `/scan`

### C. Conversation
- [ ] English question → English answer, correct tone for the chosen persona
- [ ] Egyptian Arabic question → Egyptian colloquial back (not فصحى)
- [ ] Mixed Arabic/English input → natural mixed reply
- [ ] Long conversation (30+ turns) → no crash, history trims gracefully
- [ ] First reply after cold start may take ~1 min (brain loading) — later replies fast

### D. Survival
- [ ] `taskkill /F /IM llama-server.exe` → assistant recovers within ~30 s, says brain is rejoining
- [ ] Extreme memory load (open 20 Chrome tabs) → context sheds instead of crashing
- [ ] `/exit` hides to tray; Ctrl+Alt+J brings it back; tray Exit ends the process

### E. Offline proof
- [ ] Disconnect internet → every feature still works; nothing complains about connectivity

### F. Uninstall / clean exit
- [ ] Tray Exit → `llama-server.exe` no longer in Task Manager
- [ ] Deleting the install folder leaves zero traces outside it (plus the registry entry, removed if autostart was on)

## Regression rule

Any bug found after release gets a test bullet here in the *next* version's
section before its fix ships.
