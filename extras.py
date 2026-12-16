import ast
import operator
import random
import re
import subprocess

OPS = {
    ast.Add: operator.add,
    ast.Sub: operator.sub,
    ast.Mult: operator.mul,
    ast.Div: operator.truediv,
    ast.Pow: operator.pow,
    ast.USub: operator.neg,
    ast.UAdd: operator.pos,
    ast.Mod: operator.mod,
}

WORD_OPS = [
    (r"\bplus\b|\band\b", "+"),
    (r"\bminus\b", "-"),
    (r"\btimes\b|\bmultiplied by\b|x\b", "*"),
    (r"\bdivided by\b|\bover\b", "/"),
    (r"\bpercent of\b", "/100*"),
]

WORD_POWERS = [
    (r"\bto the power of\s*(\d+)\b", r"**\1"),
    (r"\bsquared\b", "**2"),
    (r"\bcubed\b", "**3"),
]


def _eval(node):
    if isinstance(node, ast.Constant) and isinstance(node.value, (int, float)):
        return node.value
    if isinstance(node, ast.BinOp) and type(node.op) in OPS:
        return OPS[type(node.op)](_eval(node.left), _eval(node.right))
    if isinstance(node, ast.UnaryOp) and type(node.op) in OPS:
        return OPS[type(node.op)](_eval(node.operand))
    raise ValueError("unsupported expression")


def safe_calculate(text):
    expr = text.lower()
    for pattern, symbol in WORD_OPS:
        expr = re.sub(pattern, f" {symbol} ", expr)
    for pattern, symbol in WORD_POWERS:
        expr = re.sub(pattern, f" {symbol} ", expr)
    expr = expr.replace("?", " ").replace(",", "")
    expr = re.sub(r"(what(?:'s| is)|calculate|compute|how much is)", " ", expr)
    expr = re.sub(r"[^0-9+\-*/%.()\s*]", " ", expr)
    expr = " ".join(expr.split())
    if not expr or not re.search(r"\d", expr) or not re.search(r"[+\-*/%]|of", expr):
        return False, ""
    try:
        tree = ast.parse(expr, mode="eval")
        value = _eval(tree.body)
    except Exception:
        return False, ""
    if isinstance(value, float) and value.is_integer():
        value = int(value)
    return True, str(value)


def parse_duration(text):
    t = text.lower()
    m = re.search(r"(\d+(?:\.\d+)?)\s*(hours?|hrs?|h)\b", t)
    if m:
        return float(m.group(1)) * 3600
    m = re.search(r"(\d+(?:\.\d+)?)\s*(minutes?|mins?|m)\b", t)
    if m:
        return float(m.group(1)) * 60
    m = re.search(r"(\d+)\s*(seconds?|secs?|s)\b", t)
    if m:
        return float(m.group(1))
    m = re.search(r"\bhalf an hour\b", t)
    if m:
        return 1800.0
    return None


def coin_flip():
    return "Heads." if random.random() < 0.5 else "Tails."


def dice_roll():
    return f"You rolled a {random.randint(1, 6)}."


def pick_number(text):
    nums = [int(n) for n in re.findall(r"\d+", text)]
    if len(nums) >= 2 and nums[0] < nums[1]:
        return f"Your number is {random.randint(nums[0], nums[1])}."
    return f"Your number is {random.randint(1, 10)}."


def spell_word(text):
    m = re.search(r"spell\s+(?:the word\s+)?([a-z]+)", text.lower())
    if not m:
        return None
    word = m.group(1)
    letters = ", ".join(word.upper())
    return f"{word.capitalize()}: {letters}."


def clipboard_text():
    try:
        r = subprocess.run(
            ["powershell", "-NoProfile", "-Command", "Get-Clipboard"],
            capture_output=True, text=True, timeout=15,
        )
    except Exception:
        return None
    text = (r.stdout or "").strip()
    if not text:
        return None
    return " ".join(text.split())[:400]


BREATHING_LINES = [
    "Let's breathe together. Get comfortable.",
    "Breathe in through your nose... two... three... four.",
    "Hold it... two... three... four... five... six... seven.",
    "And out through your mouth, slow... two... three... four... five... six... seven... eight.",
    "Again. In... two... three... four.",
    "Hold... two... three... four... five... six... seven.",
    "And let it all go... two... three... four... five... six... seven... eight.",
    "One more. In... two... three... four.",
    "Hold... two... three... four... five... six... seven.",
    "And out, slow... two... three... four... five... six... seven... eight.",
    "There. Feel that? Your heart rate just dropped. I'm proud of you.",
]


def fmt_seconds(seconds):
    seconds = int(round(seconds))
    if seconds >= 3600:
        h = seconds // 3600
        m = (seconds % 3600) // 60
        base = f"{h} hour" + ("s" if h != 1 else "")
        if m:
            base += f" and {m} minute" + ("s" if m != 1 else "")
        return base
    if seconds >= 60:
        m = seconds // 60
        s = seconds % 60
        base = f"{m} minute" + ("s" if m != 1 else "")
        if s:
            base += f" and {s} second" + ("s" if s != 1 else "")
        return base
    return f"{seconds} second" + ("s" if seconds != 1 else "")
