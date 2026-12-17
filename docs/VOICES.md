# Heka voices — how they are chosen, and the NewVoice test report

## The two-repo structure

| Repo | Role |
|---|---|
| **Max** (this repo) | the main product: engine, installer, docs, brain, voice pack |
| **NewVoice** (`maximusartai-cloud/NewVoice`, "VocalFolds") | the experimental voice bank: a physics-based voice synthesizer, kept separate so the main product never depends on experimental code |

When a NewVoice voice passes the intelligibility test below, it can be wired
in. Until then, Heka's mouths are public Piper voices.

## The rule Joseph set

> "test the voices — if there is any problem use public used voices."

## The test (whisper round-trip)

Method: synthesize a fixed sentence with each voice, transcribe the audio
with whisper.cpp (both `tiny` and `base` models), and compare to the original
text. A voice a human can understand is a voice whisper can understand.

Reference sentence (the NewVoice demo line):
**"Hello, I am a voice built from vocal folds."**

### Control — public Piper voice (en_US-lessac-medium)

| Voice | Whisper heard | Verdict |
|---|---|---|
| Piper lessac | "Hello, I am a voice built from vocal folds." | **word-perfect** |

### NewVoice / VocalFolds — all five voices

| Voice | Type | Whisper heard | Verdict |
|---|---|---|---|
| nova | female | "Hello, I am your last sister, but here is a flat…" | fail |
| atlas | male | "The law I have your last says that by the best at last…" | fail |
| sable | male | "For law, I have your last step. By deep is that last…" | fail |
| pip | female | "But I have your last sister, but if it's a blast…" | fail |
| ember | neutral | "Hello, I have your last name tag. By the name tag…" | fail |

The repo's own pre-generated samples (`samples/atlas_hello.wav`,
`samples/nova_flagship.wav`, `samples/pip_hello.wav`, `samples/sable_hello.wav`)
were tested too — same result. The failure is in the synthesizer's
intelligibility, not in the test setup (the Piper control passed with the
identical sentence and identical whisper models).

## Decision

Per the rule above: **public Piper voices are Heka's mouths.**

## The gendered voice bank

The name picks the voice. At the naming ritual (and at every renaming), the
brain judges whether the name is masculine, feminine, or neutral, and a
random voice is drawn from the matching bank. The pick is remembered in
`soul.ini` (`voice=`), so it is the same voice every boot. Neutral names
keep the automatic per-language voice routing.

| Bank | Voices (all passed the round-trip test) |
|---|---|
| male | en_GB-alan-medium, en_US-ryan-high, en_GB-northern_english_male-medium |
| female | en_US-lessac-medium, en_US-amy-medium, en_US-hfc_female-medium |

All banks are English voices: they sing in English replies. Every other
language keeps its own native voice from the 19-language pack.

## Re-testing NewVoice voices later

Any future NewVoice voice can be tested the same way:

```bash
python -m vocalfolds "Hello, I am a voice built from vocal folds." -v nova -o test.wav
whisper-cli -m ggml-base.bin -f test.wav -nt -np
```

If the transcription matches the sentence, the voice is ready for the bank.
