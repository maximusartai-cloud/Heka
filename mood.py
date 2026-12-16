DOWN_MARKERS = [
    "tired", "exhausted", "sad", "depressed", "stressed", "anxious",
    "lonely", "awful", "terrible", "horrible", "sick", "worried",
    "overwhelmed", "burnt out", "burned out", "can't sleep", "hate my life",
    "give up", "not okay", "not ok", "feeling down", "bad day", "worst day",
]

UP_MARKERS = [
    "happy", "great", "awesome", "excited", "amazing", "good news",
    "love this", "proud", "best day", "it worked", "passed", "got the job",
]

DOWN_NOTE = (
    "Mood note: your friend sounds down, tired or worried right now. "
    "Lead with one short line of genuine care before anything else, "
    "and do not lecture."
)

UP_NOTE = (
    "Mood note: your friend sounds happy or excited right now. "
    "Match his energy and be happy for him."
)


def detect_mood(text):
    t = text.lower()
    if any(w in t for w in DOWN_MARKERS):
        return DOWN_NOTE, "down"
    if any(w in t for w in UP_MARKERS):
        return UP_NOTE, "up"
    return None, None
