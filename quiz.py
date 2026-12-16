import json
import re
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parent
RESULTS = ROOT / "data" / "quiz_results.json"


def _chat(cfg, messages):
    import requests

    r = requests.post(
        f"{cfg.get('host', 'http://localhost:11434')}/api/chat",
        json={
            "model": cfg.get("model", "llama3.2:3b"),
            "messages": messages,
            "stream": False,
            "keep_alive": cfg.get("keep_alive", "2m"),
            "options": {"num_ctx": 2048},
        },
        timeout=300,
    )
    r.raise_for_status()
    return r.json()["message"]["content"].strip()


def _parse_json(raw):
    m = re.search(r"\{.*\}", raw, re.S)
    if not m:
        raise ValueError("no json in reply")
    return json.loads(m.group(0))


def start_quiz(cfg, topic):
    prompt = (
        f"Create 5 quiz questions about '{topic}'. Reply with JSON only: "
        '{{"questions": [{"question": "...", "answer": "..."}]}}. '
        "Each question must be answerable in one short spoken sentence."
    )
    raw = _chat(cfg, [{"role": "user", "content": prompt}])
    data = _parse_json(raw)
    questions = [q for q in (data.get("questions") or []) if q.get("question") and q.get("answer")][:5]
    if not questions:
        raise ValueError("no questions")
    return {"topic": topic, "questions": questions, "index": 0, "score": 0, "missed": []}


def judge_answer(cfg, question, expected, user_answer):
    prompt = (
        f"Quiz question: {question}\nExpected answer: {expected}\n"
        f"Friend's answer: {user_answer}\n"
        "Is the friend's answer essentially correct? Reply JSON only: "
        '{"correct": true or false, "feedback": "one short spoken sentence"}.'
    )
    raw = _chat(cfg, [{"role": "user", "content": prompt}])
    try:
        data = _parse_json(raw)
        return bool(data.get("correct")), str(data.get("feedback", "")).strip()
    except Exception:
        ok = user_answer.strip().lower()[:20] in expected.lower()
        return ok, "The expected answer was: " + expected


def save_results(topic, score, total, missed):
    RESULTS.parent.mkdir(exist_ok=True)
    results = []
    if RESULTS.exists():
        try:
            results = json.loads(RESULTS.read_text(encoding="utf-8"))
        except Exception:
            results = []
    results.append({
        "date": datetime.now().isoformat(timespec="seconds"),
        "topic": topic,
        "score": score,
        "total": total,
        "missed": missed,
    })
    RESULTS.write_text(json.dumps(results[-20:], indent=2), encoding="utf-8")


def last_weak():
    if not RESULTS.exists():
        return []
    try:
        results = json.loads(RESULTS.read_text(encoding="utf-8"))
        return results[-1].get("missed", [])
    except Exception:
        return []
