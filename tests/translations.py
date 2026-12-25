#!/usr/bin/env -S uv run
# /// script
# requires-python = ">=3.11"
# dependencies = ["pyyaml"]
# ///
"""Checks the files in firmware/translations: uv run tests/translations.py"""

import re
import sys
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parent.parent
COMPLETE = {"en", "de"}  # other languages may have gaps, English fills them
EXTRA = {"date_short": {"month"}}  # offered by the firmware, but not used in English
problems = []

files = {path.stem: yaml.safe_load(path.read_text()) for path in sorted((ROOT / "firmware/translations").glob("*.yaml"))}
code = "".join(path.read_text() for path in (ROOT / "firmware/cpp").glob("*.h"))
english = files["en"]


def words(text):
    return set(re.findall(r"\{(\w+)\}", text))


# Texts the firmware uses, against the English file
for key in set(re.findall(r'tr\("(\w+)"', code)) - set(english):
    if not key.endswith("_"):  # tr("months_" + ...)
        problems.append(f"firmware/cpp uses '{key}', but en.yaml does not have it")
conditions = {"condition_" + key for key in re.findall(r'\{"([a-z-]+)", (?:"\\U|ICON_)', code)}
for key in conditions - set(english):
    problems.append(f"en.yaml has no '{key}'")
for key, text in english.items():
    if key not in conditions and f'"{key}' not in code:
        problems.append(f"en.yaml: '{key}' is not used any more")

# Every language against the English file
for language, texts in files.items():
    for key, text in texts.items():
        if key not in english:
            problems.append(f"{language}.yaml: unknown text '{key}'")
            continue
        expected = english[key]
        entries = text if isinstance(text, list) else [text]
        if type(text) is not type(expected) or not all(isinstance(entry, str) for entry in entries):
            problems.append(f"{language}.yaml: '{key}' must be {'a list' if isinstance(expected, list) else 'a text'}, perhaps in quotes")
            continue
        if isinstance(expected, list):
            if len(text) != len(expected):
                problems.append(f"{language}.yaml: '{key}' needs {len(expected)} entries, not {len(text)}")
        elif unknown := words(text) - words(expected) - EXTRA.get(key, set()):
            problems.append(f"{language}.yaml: '{key}' has the unknown {{{', '.join(unknown)}}}")
        elif key not in EXTRA and (lost := words(expected) - words(text)):
            problems.append(f"{language}.yaml: '{key}' has lost {{{', '.join(lost)}}}")
        if foreign := {c for entry in entries for c in entry if ord(c) > 0x17F and c not in "–—‘’‚“”„…€"}:
            problems.append(f"{language}.yaml: '{key}': the font does not have {' '.join(sorted(foreign))}, see docs/translations.md")
    missing = [key for key in english if key not in texts]
    print(f"{language}: {100 * (len(english) - len(missing)) // len(english)} %", *(["in English:", ", ".join(missing)] if missing else []))
    if missing and language in COMPLETE:
        problems.append(f"{language}.yaml must be complete")

for problem in problems:
    print("FAILED ", problem)
sys.exit(bool(problems))
