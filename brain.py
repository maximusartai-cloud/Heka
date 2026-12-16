import json
import re

import requests

SENTENCE_END = re.compile(r"[.!?](?=\s|$)")


class Brain:
    def __init__(self, cfg, system_provider):
        self.host = cfg.get("host", "http://localhost:11434")
        self.model = cfg.get("model", "llama3.2:3b")
        self.keep_alive = cfg.get("keep_alive", "2m")
        self.num_ctx = cfg.get("num_ctx", 2048)
        self.num_predict = cfg.get("num_predict", 180)
        self.system_provider = system_provider
        self.history = []

    def _payload(self, messages, stream):
        return {
            "model": self.model,
            "messages": messages,
            "stream": stream,
            "keep_alive": self.keep_alive,
            "options": {"num_ctx": self.num_ctx, "num_predict": self.num_predict},
        }

    def _build_messages(self, text, mood_note):
        messages = [{"role": "system", "content": self.system_provider()}]
        messages += self.history[-8:]
        if mood_note:
            messages.append({"role": "system", "content": mood_note})
        messages.append({"role": "user", "content": text})
        return messages

    def _remember(self, text, reply):
        reply = reply.strip()
        if reply:
            self.history += [
                {"role": "user", "content": text},
                {"role": "assistant", "content": reply},
            ]
            self.history = self.history[-8:]

    def reply_stream(self, text, mood_note=None):
        messages = self._build_messages(text, mood_note)
        spoken = []
        buffer = ""

        def finish():
            self._remember(text, " ".join(spoken))

        try:
            with requests.post(
                f"{self.host}/api/chat",
                json=self._payload(messages, True),
                stream=True,
                timeout=300,
            ) as r:
                r.raise_for_status()
                for line in r.iter_lines():
                    if not line:
                        continue
                    chunk = json.loads(line)
                    if chunk.get("error"):
                        raise RuntimeError(chunk["error"])
                    buffer += chunk.get("message", {}).get("content", "")
                    while True:
                        m = SENTENCE_END.search(buffer)
                        if not m:
                            break
                        sentence = buffer[: m.end()].strip()
                        buffer = buffer[m.end():]
                        if sentence:
                            spoken.append(sentence)
                            yield sentence
                    if chunk.get("done"):
                        break
        except Exception:
            if not spoken:
                raise
            finish()
            return
        tail = buffer.strip()
        if tail:
            spoken.append(tail)
            yield tail
        finish()

    def reply(self, text, mood_note=None):
        messages = self._build_messages(text, mood_note)
        r = requests.post(
            f"{self.host}/api/chat",
            json=self._payload(messages, False),
            timeout=300,
        )
        r.raise_for_status()
        reply = r.json()["message"]["content"].strip()
        self._remember(text, reply)
        return reply

    def unload(self):
        try:
            requests.post(
                f"{self.host}/api/generate",
                json={"model": self.model, "keep_alive": 0},
                timeout=10,
            )
        except requests.RequestException:
            pass
