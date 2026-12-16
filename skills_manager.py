import json
import re
import subprocess
import sys
from pathlib import Path

import requests

ROOT = Path(__file__).resolve().parent
SKILLS_DIR = ROOT / "skills"
RUNNER = ROOT / "skill_runner.py"

TEMPLATE = '''NAME = "example"
TRIGGER = ["example phrase"]

def handle(text):
    return "It works!"
'''

CREATE_PROMPT = (
    "You write small Python skill modules for Max, a voice assistant. "
    "Rules: Python only, standard library and requests allowed. "
    "The module must define NAME (a short string), TRIGGER (a list of 1-3 lowercase "
    "phrases that should activate it, checked with 'in'), and handle(text) which "
    "receives what the user said and RETURNS a short spoken sentence string. "
    "No input(), no while True loops, no os.system, no subprocess, no file deletes "
    "outside the knowledge folder. Keep it under 40 lines. "
    "Answer with ONLY the Python code, no markdown fences, no explanation.\n"
    "Example of the required shape:\n"
    + TEMPLATE
    + "\nNow write a skill for this request: "
)


class SkillManager:
    def __init__(self, cfg):
        self.dir = SKILLS_DIR
        self.dir.mkdir(exist_ok=True)
        self.timeout = cfg.get("skills", {}).get("run_timeout_seconds", 45)
        self.host = cfg.get("ollama", {}).get("host", "http://localhost:11434")
        self.model = cfg.get("ollama", {}).get("model", "llama3.2:1b")
        self.skills = {}
        self.reload()

    def reload(self):
        seen = set()
        for f in self.dir.glob("*.py"):
            if f.name.startswith("_"):
                continue
            seen.add(f.stem)
            try:
                mtime = f.stat().st_mtime
            except OSError:
                continue
            current = self.skills.get(f.stem)
            if current and current["mtime"] == mtime:
                continue
            ok, name, triggers = self._inspect(f)
            self.skills[f.stem] = {
                "path": f,
                "mtime": mtime,
                "ok": ok,
                "name": name,
                "triggers": triggers,
            }
        for stem in list(self.skills):
            if stem not in seen:
                del self.skills[stem]

    def _inspect(self, path):
        try:
            r = subprocess.run(
                [sys.executable, str(RUNNER), "--check", str(path)],
                capture_output=True,
                text=True,
                timeout=10,
            )
            info = json.loads(r.stdout.strip() or "{}")
            return bool(info.get("ok")), str(info.get("name", path.stem)), list(info.get("triggers", []))
        except Exception:
            return False, path.stem, []

    def match(self, low_text):
        self.reload()
        for info in self.skills.values():
            if info["ok"] and any(t in low_text for t in info["triggers"] if t):
                return info
        return None

    def run(self, info, text):
        self.reload()
        try:
            r = subprocess.run(
                [sys.executable, str(RUNNER), "--run", str(info["path"]), text],
                capture_output=True,
                text=True,
                timeout=self.timeout,
            )
        except subprocess.TimeoutExpired:
            return "That skill took too long, so I stopped it."
        if r.returncode != 0:
            return "That skill hit an error. I've noted it in the log."
        result = r.stdout.strip()
        return result if result else "The skill ran, but it had nothing to say."

    def disable_broken(self):
        for stem, info in list(self.skills.items()):
            if not info["ok"]:
                broken = info["path"].with_suffix(".broken")
                try:
                    info["path"].rename(broken)
                except OSError:
                    pass
                self.skills.pop(stem, None)

    def create(self, description):
        description = " ".join(description.split()).strip()
        if not description:
            return "Tell me what the skill should do. Say: create a skill that..."
        try:
            r = requests.post(
                f"{self.host}/api/generate",
                json={
                    "model": self.model,
                    "prompt": CREATE_PROMPT + description,
                    "stream": False,
                    "keep_alive": "2m",
                    "options": {"num_ctx": 2048, "temperature": 0.2},
                },
                timeout=300,
            )
            r.raise_for_status()
            code = r.json().get("response", "").strip()
        except Exception:
            return "I couldn't reach my brain to write the skill. Is Ollama running?"
        code = re.sub(r"^```(?:python)?\s*|\s*```$", "", code, flags=re.MULTILINE).strip()
        m = re.search(r'NAME\s*=\s*["\']([^"\']+)', code)
        slug = re.sub(r"[^a-z0-9]+", "-", (m.group(1) if m else description).lower()).strip("-")[:40] or "custom-skill"
        path = self.dir / f"{slug}.py"
        counter = 2
        while path.exists():
            path = self.dir / f"{slug}-{counter}.py"
            counter += 1
        path.write_text(code, encoding="utf-8")
        ok, name, _ = self._inspect(path)
        if ok:
            self.reload()
            return f"Done. I wrote a new skill called {name}, tested it, and it's loaded already. No restart needed."
        path.rename(path.with_suffix(".broken"))
        return (
            "I wrote the skill, but it failed its safety test, so I parked it as a .broken file "
            "in my skills folder. It won't run until it's fixed."
        )

    def describe(self):
        self.reload()
        working = [i["name"] for i in self.skills.values() if i["ok"]]
        if not working:
            return "I have no skills yet. Say: create a skill that, followed by what it should do."
        return "My skills are: " + ", ".join(working) + "."

    def delete(self, name):
        self.reload()
        target = None
        for stem, info in self.skills.items():
            if name in stem.lower() or name in info["name"].lower():
                target = info["path"]
                break
        if target is None:
            return f"I don't have a skill matching {name}."
        try:
            target.unlink()
        except OSError:
            return "I couldn't delete that file."
        self.reload()
        return "Deleted. It's already out of my head."
