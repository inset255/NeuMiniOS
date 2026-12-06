#!/usr/bin/env python3
"""End-to-end CLI tests for NeuMiniOS.

Different from tests/test_neu.c: this script drives the real binary through
stdin and checks what the user actually sees. It is optional tooling (the C
test suite is the required one) and only needs the Python 3 standard library.

Usage:
    python3 tests/cli_test.py [--exe PATH]
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
TMP = os.path.join(HERE, ".tmp")


def default_exe() -> str:
    name = "neuromini.exe" if os.name == "nt" else "neuromini"
    return os.path.join(ROOT, name)


class Case:
    def __init__(self, name, commands, must_contain=(), must_not_contain=(),
                 env=None, exit_code=0):
        self.name = name
        self.commands = commands
        self.must_contain = must_contain
        self.must_not_contain = must_not_contain
        self.env = env or {}
        self.exit_code = exit_code


CASES = [
    Case(
        "help and file table",
        ["help", "list"],
        must_contain=[
            "NeuMiniOS 0.2.0",
            "NeuMiniOS commands:",
            "  list                         List files",
            "Files: 7/10 in use",
            "demo.bin",
            "notes.txt",
        ],
    ),
    Case(
        "view text, binary and empty files",
        ["view notes.txt", "view demo.bin", "view empty.bin"],
        must_contain=[
            "--- notes.txt (",
            "--- demo.bin (",
            "binary) ---",
            "00000000  4e 45 55 42",
            "|NEUB",
            "(empty file)",
        ],
    ),
    Case(
        "copy, rename and delete",
        ["copy notes.txt notes-copy.txt", "rename notes-copy.txt backup.txt",
         "list", "delete backup.txt", "list"],
        must_contain=[
            "Copied 'notes.txt' to 'notes-copy.txt'.",
            "Renamed 'notes-copy.txt' to 'backup.txt'.",
            "Deleted 'backup.txt'.",
            "Files: 7/10 in use",
        ],
    ),
    Case(
        "run creates a process",
        ["run demo.bin", "plist", "stop 1", "plist"],
        must_contain=[
            "[BOOT] Image 'demo.bin' accepted:",
            "entry 0x00001000",
            "[BOOT] Loaded 'demo.bin' as PID 1.",
            "Processes: 1/16",
            "PID 1 ('demo.bin') stopped.",
        ],
    ),
    Case(
        "run failure paths",
        [
            "run missing.bin",
            "run empty.bin",
            "run bad.bin",
            "run trunc.bin",
            "run notes.txt",
            "run",
        ],
        must_contain=[
            "[BOOT] Image 'missing.bin' was not found.",
            "Error: run failed: not found.",
            "[BOOT] Rejected 'empty.bin': image is empty.",
            "[BOOT] Rejected 'bad.bin': bad magic (not a NeuMiniOS image).",
            "[BOOT] Rejected 'trunc.bin': payload size does not match",
            "Error: run failed: invalid argument.",
            "Usage: run <file>",
        ],
        must_not_contain=["[BOOT] Loaded"],
    ),
    Case(
        "command line errors",
        ["view", "copy a.txt", "rename", "list a b c d",
         "stop abc", "stop 0", "unknown", "delete"],
        must_contain=[
            "Usage: view <file>",
            "Usage: copy <file> <new file>",
            "Usage: rename <file> <new name>",
            "Error: too many arguments.",
            "Error: PID must be a positive integer.",
            "Error: No such command 'unknown'.",
            "Usage: delete <file>",
        ],
    ),
    Case(
        "protected file is read-only for a student",
        ["delete sys.bin", "rename sys.bin notes.txt", "copy notes.txt sys.bin",
         "view sys.bin"],
        must_contain=[
            "Error: delete failed: permission denied.",
            "Error: rename failed: permission denied.",
            "Error: copy failed: permission denied.",
            "--- sys.bin (",
        ],
    ),
    Case(
        "guest session can read but not change anything",
        ["list", "delete notes.txt", "run demo.bin", "stop 1", "plist"],
        must_contain=[
            "[SEC] Session user: guest",
            "Error: delete failed: permission denied.",
            "Error: run failed: permission denied.",
            "Error: stop failed: permission denied.",
            "Processes: 0/16",
        ],
        env={"NEUMINIOS_USER": "guest"},
    ),
    Case(
        "admin session may touch protected files",
        ["delete sys.bin", "list"],
        must_contain=[
            "[SEC] Session user: admin",
            "Deleted 'sys.bin'.",
            "Files: 6/10 in use",
        ],
        env={"NEUMINIOS_USER": "admin"},
    ),
    Case(
        "unknown user falls back to student",
        ["list"],
        must_contain=[
            "[SEC] Unknown user 'no-such-user'; falling back to 'student'.",
            "[SEC] Session user: student",
        ],
        env={"NEUMINIOS_USER": "no-such-user"},
    ),
    Case(
        "over-long input line is rejected as a whole",
        ["x" * 200 + " list", "list"],
        must_contain=[
            "Error: input line is too long.",
            "Files: 7/10 in use",
        ],
        must_not_contain=["No such command"],
    ),
    Case(
        "empty lines and whitespace are skipped",
        ["", "   ", "\t", "list"],
        must_contain=["Files: 7/10 in use"],
    ),
]


def run_case(exe: str, case: Case) -> list[str]:
    env = os.environ.copy()
    env.pop("NEUMINIOS_USER", None)
    env.update(case.env)

    # Files instead of pipes: works everywhere, and some sandboxes forbid
    # creating pipes between processes.
    os.makedirs(TMP, exist_ok=True)
    stdin_path = os.path.join(TMP, "stdin.txt")
    stdout_path = os.path.join(TMP, "stdout.txt")
    stderr_path = os.path.join(TMP, "stderr.txt")

    with open(stdin_path, "w", encoding="utf-8", newline="\n") as stdin_file:
        stdin_file.write("\n".join(case.commands + ["exit"]) + "\n")

    with open(stdin_path, "r", encoding="utf-8") as stdin_file, \
            open(stdout_path, "w", encoding="utf-8") as stdout_file, \
            open(stderr_path, "w", encoding="utf-8") as stderr_file:
        proc = subprocess.run(
            [exe],
            stdin=stdin_file,
            stdout=stdout_file,
            stderr=stderr_file,
            env=env,
            cwd=ROOT,
            timeout=60,
        )

    with open(stdout_path, "r", encoding="utf-8", errors="replace") as f:
        output = f.read().replace("\r\n", "\n")
    with open(stderr_path, "r", encoding="utf-8", errors="replace") as f:
        error_text = f.read().strip()

    problems = []

    if proc.returncode != case.exit_code:
        problems.append(
            f"exit code {proc.returncode}, expected {case.exit_code}")
    if error_text:
        problems.append(f"unexpected stderr: {error_text!r}")

    for needle in case.must_contain:
        if needle not in output:
            problems.append(f"missing expected output: {needle!r}")
    for needle in case.must_not_contain:
        if needle in output:
            problems.append(f"unexpected output: {needle!r}")

    if problems:
        problems.append("--- output was ---\n" + output.rstrip())
    return problems


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", default=default_exe())
    args = parser.parse_args()

    if not os.path.exists(args.exe):
        print(f"error: {args.exe} not found; build the project first",
              file=sys.stderr)
        return 2

    failed = 0
    try:
        for case in CASES:
            problems = run_case(args.exe, case)
            if problems:
                failed += 1
                print(f"FAIL {case.name}")
                for problem in problems:
                    print("     " + problem.replace("\n", "\n     "))
            else:
                print(f"ok   {case.name}")
    finally:
        shutil.rmtree(TMP, ignore_errors=True)

    total = len(CASES)
    print(f"\n{total - failed}/{total} CLI cases passed.")
    if failed:
        print("CLI RESULT: FAIL")
        return 1
    print("CLI RESULT: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
