import requests


class Brain:
    def __init__(self, cfg, system_provider):
        self.host = cfg.get("host", "http://localhost:11434")
        self.model = cfg.get("model", "llama3.2:3b")
        self.keep_alive = cfg.get("keep_alive", "2m")
        self.num_ctx = cfg.get("num_ctx", 2048)
        self.system_provider = system_provider
        self.history = []

    def reply(self, text):
        messages = [{"role": "system", "content": self.system_provider()}]
        messages += self.history
        messages.append({"role": "user", "content": text})
        r = requests.post(
            f"{self.host}/api/chat",
            json={
                "model": self.model,
                "messages": messages,
                "stream": False,
                "keep_alive": self.keep_alive,
                "options": {"num_ctx": self.num_ctx},
            },
            timeout=300,
        )
        r.raise_for_status()
        reply = r.json()["message"]["content"].strip()
        self.history += [
            {"role": "user", "content": text},
            {"role": "assistant", "content": reply},
        ]
        self.history = self.history[-8:]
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
