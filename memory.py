from pathlib import Path


class Memory:
    def __init__(self, path):
        self.path = Path(path)
        self.facts = []
        if self.path.exists():
            self.facts = [
                line.strip()
                for line in self.path.read_text(encoding="utf-8").splitlines()
                if line.strip()
            ]

    def add(self, text):
        text = " ".join(text.split()).strip(" ,.")
        if not text:
            return False
        if text not in self.facts:
            self.facts.append(text)
        self.save()
        return True

    def clear(self):
        self.facts = []
        self.save()

    def save(self):
        self.path.parent.mkdir(parents=True, exist_ok=True)
        self.path.write_text("\n".join(self.facts), encoding="utf-8")

    def describe(self):
        if not self.facts:
            return (
                "I don't remember anything about you yet. "
                "Tell me things with: remember that, followed by the thing."
            )
        return "Here's what I remember about you. " + ". ".join(self.facts[-6:]) + "."
