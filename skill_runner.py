import importlib.util
import json
import sys


def load_module(path):
    spec = importlib.util.spec_from_file_location("max_skill", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def main():
    mode = sys.argv[1]
    path = sys.argv[2]
    try:
        mod = load_module(path)
        if mode == "--check":
            triggers = getattr(mod, "TRIGGER", [])
            ok = (
                all(hasattr(mod, a) for a in ("NAME", "TRIGGER", "handle"))
                and isinstance(triggers, list)
                and callable(getattr(mod, "handle", None))
            )
            print(
                json.dumps(
                    {
                        "ok": bool(ok),
                        "name": str(getattr(mod, "NAME", path)),
                        "triggers": [str(t).lower() for t in triggers] if isinstance(triggers, list) else [],
                    }
                )
            )
            return
        text = sys.argv[3] if len(sys.argv) > 3 else ""
        result = mod.handle(text)
        print(str(result))
    except Exception as e:
        print(f"ERROR: {e}", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()
