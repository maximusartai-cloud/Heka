# Heka tests

## logic_fuzz.cpp — million-scale decision-logic battery

`logic_fuzz.cpp` is generated from `src/heka.cpp`: ten pure functions
(Lower, AsciiLower, Trimmed, ConfigValue, EscapeJson, VoiceLangFor,
SaidYes, SaidNo, PersonaFromSpeech, StripAndExecute) are extracted
verbatim and hammered with ~21.7 million checks — exhaustive UTF-8
script matrices, JSON round-trips over all 255 byte values, malformed
intent tags, noisy yes/no corpora, and randomized INI parsing.

Rebuild and run (any Linux/macOS with g++; functions are pure C++):

    python3 tests/extract_and_fuzz.py   # regenerate verbatim extraction
    g++ -O2 -std=c++17 -o logic_fuzz tests/logic_fuzz.cpp
    ./logic_fuzz

Expected output ends with `FAILURES : 0`.

Not covered here (needs real Windows hardware + microphone): audio
round-trips, the watchdog, the tray — those are the human-run protocol
in `docs/TESTING.md`.
