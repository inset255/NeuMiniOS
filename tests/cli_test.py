#!/usr/bin/env python3
"""NeuMiniOS 端到端 CLI 测试。

和 tests/test_neu.c 的分工：
  test_neu.c  直接调模块函数，验证接口合同
  本脚本      真启动 ./neuromini，用 stdin 喂命令，断言用户看到的文字

**只能在 Linux / WSL 里跑**（run 用的是 fork + exec）。

用法：
    python3 tests/cli_test.py [--exe PATH]

只用 Python 3 标准库；用文件重定向而不是管道，任何环境都能跑。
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
    return os.path.join(ROOT, "neuromini")


class Case:
    def __init__(self, name, commands, must_contain=(), must_not_contain=()):
        self.name = name
        self.commands = commands
        self.must_contain = must_contain
        self.must_not_contain = must_not_contain


CASES = [
    Case(
        "启动 + help + list",
        ["help", "list"],
        must_contain=[
            "NeuMiniOS 0.3.0",
            "[BOOT] 1. creating the Disk Image in memory (65536 bytes)",
            "[BOOT] 2. loading files from 'disk'",
            "[BOOT] 4. logged in as guest",
            "[BOOT] 5. starting the CLI",
            "$ NeuMiniOS commands:",
            "  login <user> <password>      Log in as a user",
            "  protect <file> <user>        Let only that user use a file",
            "  unprotect <file>             Remove the protection (root only)",
            "NAME", "SIZE", "TYPE",
            "notes.txt", "helloworld", "program", "data",
        ],
    ),
    Case(
        "view：文本和二进制",
        ["view notes.txt", "view helloworld"],
        must_contain=[
            "NeuMiniOS demo notes.",
            "(binary file, ",
        ],
    ),
    Case(
        "copy / rename / delete",
        ["copy notes.txt copy1.txt", "rename copy1.txt copy2.txt",
         "list", "delete copy2.txt", "list"],
        must_contain=[
            "Copied 'notes.txt' to 'copy1.txt'.",
            "Renamed 'copy1.txt' to 'copy2.txt'.",
            "Deleted 'copy2.txt'.",
        ],
        must_not_contain=["copy2.txt                    266"],
    ),
    Case(
        "run helloworld：真的执行程序",
        ["run helloworld"],
        must_contain=[
            "Hello World",
            "[BOOT] Loaded 'helloworld' as PID 1.",
        ],
    ),
    Case(
        "run worker + plist + stop",
        ["run worker", "plist", "stop 1", "plist"],
        must_contain=[
            "worker started",
            "ID", "NAME", "STATE", "LINUX PID",
            "worker", "running",
            "No processes running.",
        ],
    ),
    Case(
        "安全：login / protect / unprotect",
        [
            "protect notes.txt alice",
            "login root root",
            "protect notes.txt alice",
            "login guest guest",
            "view notes.txt",
            "login alice 1234",
            "view notes.txt",
            "login root root",
            "unprotect notes.txt",
            "login guest guest",
            "view notes.txt",
        ],
        must_contain=[
            "Error: protect failed: permission denied.",
            "Logged in as root",
            "'alice' may now view and run 'notes.txt'.",
            "Logged in as guest",
            "Error: view failed: permission denied.",
            "Logged in as alice",
            "NeuMiniOS demo notes.",
            "'notes.txt' is no longer protected.",
        ],
    ),
    Case(
        "安全：登录失败不改当前用户",
        ["login root wrong", "view notes.txt", "login guest guest"],
        must_contain=[
            "Error: login failed: authentication failed.",
            "Logged in as guest",
        ],
    ),
    Case(
        "参数与错误路径",
        ["run", "run no-such-file", "run notes.txt",
         "stop abc", "stop 99", "login", "protect notes.txt",
         "unknown", "list a b c d e f", "delete"],
        must_contain=[
            "Usage: run <file>",
            "Error: run failed: not found.",
            "Error: run failed: invalid argument.",
            "Error: PID must be a positive integer.",
            "Error: stop failed: not found.",
            "Usage: login <user> <password>",
            "Usage: protect <file> <user>",
            "Error: No such command 'unknown'.",
            "Error: too many arguments.",
            "Usage: delete <file>",
        ],
    ),
    Case(
        "空行与空白行被跳过",
        ["", "   ", "\t", "list"],
        must_contain=["NAME", "notes.txt"],
    ),
    Case(
        "超长输入行整行丢弃",
        ["x" * 200 + " list", "list"],
        must_contain=[
            "Error: input line is too long.",
            "notes.txt",
        ],
        must_not_contain=["No such command"],
    ),
]


def run_case(exe: str, case: Case) -> list[str]:
    # 用文件而不是管道：可移植，且某些沙箱禁止进程间管道
    os.makedirs(TMP, exist_ok=True)
    stdin_path = os.path.join(TMP, "stdin.txt")
    stdout_path = os.path.join(TMP, "stdout.txt")
    stderr_path = os.path.join(TMP, "stderr.txt")

    with open(stdin_path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(case.commands + ["exit"]) + "\n")

    env = os.environ.copy()

    with open(stdin_path, "r", encoding="utf-8") as stdin_file, \
            open(stdout_path, "w", encoding="utf-8") as stdout_file, \
            open(stderr_path, "w", encoding="utf-8") as stderr_file:
        proc = subprocess.run(
            [exe, "disk"],
            stdin=stdin_file,
            stdout=stdout_file,
            stderr=stderr_file,
            env=env,
            cwd=ROOT,
            timeout=120,
        )

    with open(stdout_path, "r", encoding="utf-8", errors="replace") as handle:
        output = handle.read().replace("\r\n", "\n")
    with open(stderr_path, "r", encoding="utf-8", errors="replace") as handle:
        error_text = handle.read().strip()

    problems = []
    if proc.returncode != 0:
        problems.append(f"退出码 {proc.returncode}，应为 0")
    if error_text:
        problems.append(f"stderr 不该有输出：{error_text!r}")

    for needle in case.must_contain:
        if needle not in output:
            problems.append(f"缺少预期输出：{needle!r}")
    for needle in case.must_not_contain:
        if needle in output:
            problems.append(f"出现了不该有的输出：{needle!r}")

    if problems:
        problems.append("--- 实际输出 ---\n" + output.rstrip())
    return problems


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", default=default_exe())
    args = parser.parse_args()

    if os.name == "nt":
        print("这个脚本要在 Linux / WSL 里跑（run 用的是 fork + exec）",
              file=sys.stderr)
        return 2
    if not os.path.exists(args.exe):
        print(f"找不到 {args.exe}，先 make", file=sys.stderr)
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
    print(f"\n{total - failed}/{total} 个 CLI 场景通过。")
    if failed:
        print("CLI RESULT: FAIL")
        return 1
    print("CLI RESULT: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
