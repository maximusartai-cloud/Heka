"""Max's phone-side companion. Lightweight: talks to the laptop brain over the network."""
import os
import sys

import requests

HOST = os.environ.get("MAX_HOST", "http://192.168.1.10:11434")
MODEL = os.environ.get("MAX_MODEL", "llama3.2:3b")

SYSTEM = (
    "You are Max, a loyal AI best friend. You are currently talking from your friend's phone. "
    "Keep replies to one or three short sentences, plain friendly speech, no lists, no emojis. "
    "You are honest that you're an AI, and proudly his."
)

def main():
    print("Max (phone companion). Type 'exit' to quit.")
    print(f"Talking to my home brain at {HOST}")
    print("If it doesn't answer, set MAX_HOST to your laptop's IP, or install Ollama here.")
    history = []
    while True:
        try:
            text = input("you> ").strip()
        except (EOFError, KeyboardInterrupt):
            break
        if not text:
            continue
        if text.lower() in ("exit", "quit"):
            break
        messages = [{"role": "system", "content": SYSTEM}]
        messages += history[-8:]
        messages.append({"role": "user", "content": text})
        try:
            r = requests.post(
                f"{HOST}/api/chat",
                json={
                    "model": MODEL,
                    "messages": messages,
                    "stream": False,
                    "keep_alive": "5m",
                    "options": {"num_ctx": 2048},
                },
                timeout=120,
            )
            r.raise_for_status()
            reply = r.json()["message"]["content"].strip()
        except Exception:
            reply = "I can't reach my home brain right now. Check that the laptop is on and Ollama is running."
        history += [{"role": "user", "content": text}, {"role": "assistant", "content": reply}]
        print(f"max> {reply}")
    print("Max: see you.")

if __name__ == "__main__":
    main()
