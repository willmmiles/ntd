#!/usr/bin/env python3
"""Check that every test is registered to run.

Unity runs what RUN_TEST lists, so a test that is written but never listed is silently
dead.  Within each suite (test/test_*/), every test_*() must be run exactly once, and
every RUN_TEST must name a test.

    python3 test/check_registration.py
"""

import pathlib
import re
import sys

TEST = pathlib.Path(__file__).parent
DEFINED = re.compile(r"^\s*static\s+void\s+(test_\w+)\s*\(\s*void\s*\)", re.M)
REGISTERED = re.compile(r"^\s*RUN_TEST\s*\(\s*(test_\w+)\s*\)", re.M)


def main() -> int:
    problems = []
    total = 0
    for suite in sorted(p for p in TEST.glob("test_*") if p.is_dir()):
        defined, registered = set(), []
        for path in sorted(suite.rglob("*.cpp")):
            text = path.read_text()
            defined |= set(DEFINED.findall(text))
            registered += REGISTERED.findall(text)
        total += len(defined)
        for name in sorted(defined - set(registered)):
            problems.append(f"{suite.name}: {name} is never run -- add RUN_TEST({name})")
        for name in sorted(set(registered) - defined):
            problems.append(f"{suite.name}: RUN_TEST({name}) has no such test")
        for name in sorted({n for n in registered if registered.count(n) > 1}):
            problems.append(f"{suite.name}: {name} is run more than once")
    if problems:
        print("\n".join(problems), file=sys.stderr)
        return 1
    print(f"{total} tests, all registered")
    return 0


if __name__ == "__main__":
    sys.exit(main())
