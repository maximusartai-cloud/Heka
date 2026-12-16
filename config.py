import copy
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parent

DEFAULTS = {
    "assistant_name": "Max",
    "ollama": {
        "host": "http://localhost:11434",
        "model": "llama3.2:3b",
        "keep_alive": "2m",
        "num_ctx": 2048,
    },
    "stt": {"model": "small", "compute_type": "int8"},
    "wake_word": {
        "engine": "listen",
        "phrase": "hey max",
        "listen_model": "tiny",
        "name": "hey_jarvis",
        "threshold": 0.5,
    },
    "tts": {"backend": "piper", "piper_voice": "en_US-amy-medium", "xtts_speaker_wav": "voice/sample.wav"},
    "audio": {
        "sample_rate": 16000,
        "block_seconds": 0.8,
        "silence_seconds": 1.0,
        "max_command_seconds": 12,
        "energy_threshold": 300,
    },
    "reminders": {"check_interval_seconds": 20},
    "skills": {"run_timeout_seconds": 45},
    "knowledge": {"enabled": True, "update_interval_hours": 24},
    "selfbrain": {"thought_interval_hours": 6},
    "safety": {"disk_warn_percent": 10},
}


def load_config():
    cfg = copy.deepcopy(DEFAULTS)
    path = ROOT / "config.yaml"
    if path.exists():
        user = yaml.safe_load(path.read_text(encoding="utf-8")) or {}
        for key, value in user.items():
            if isinstance(value, dict) and isinstance(cfg.get(key), dict):
                cfg[key].update(value)
            else:
                cfg[key] = value
    return cfg
