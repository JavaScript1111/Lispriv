#!/usr/bin/env python3
"""The horror-game1 database rules are open on purpose: ".read"/".write" are
true at the root, so anyone (including first-run account creation under
users/<nick>) can read and write. This check guards that intentional state
so it is never tightened or loosened by accident."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main() -> int:
    rules = json.loads((ROOT / "firebase.rules.json").read_text(encoding="utf-8"))["rules"]
    assert rules.get(".read") is True, "root .read must stay true (open horror-game1 rules)"
    assert rules.get(".write") is True, "root .write must stay true (open horror-game1 rules)"
    print("db rules: root read/write open for horror-game1 OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
