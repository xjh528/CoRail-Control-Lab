# SPDX-License-Identifier: Apache-2.0
"""Build/test from any directory. No network, hardware, or third-party packages."""
import argparse
import csv
import io
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build"
SCENARIOS = ("forward", "reverse", "fault", "dropout")


def check(condition, message):
    if not condition:
        raise SystemExit(message)


def build(compiler, source):
    exe = OUT / (Path(source).stem + (".exe" if os.name == "nt" else ""))
    flags = "-std=c99 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -O2"
    subprocess.run([compiler, *flags.split(), "-Iinclude", "src/wlc.c",
                    "src/mcb.c", source, "-o", str(exe)], cwd=ROOT, check=True)
    return exe


def verify(data, mode):
    rows = list(csv.reader(io.StringIO(data)))
    check(rows.pop(0) == "tick,pair,phase,left,right,target,speed".split(","), "header")
    check(rows and len(rows) % 6 == 0, "incomplete sample")
    order = []
    last = ["wait"] * 6
    for k in range(len(rows) // 6):
        block = rows[6*k:6*k+6]
        moving = 0
        for j, row in enumerate(block):
            tick, pair, phase, left, right, goal, speed = row
            check(int(tick) == k and int(pair) == j + 1, "sequence")
            check(all(0 <= int(x) <= 1000 for x in [left, right, goal]), "position")
            terminal = k == len(rows) // 6 - 1
            expected = 0 if terminal else (-60 if mode == "reverse" else 60)
            check(int(speed) == expected, "travel speed")
            moving += phase in ("retract", "extend")
            if last[j] != phase:
                if phase not in ("fault", "stop"):
                    check({"wait": "retract", "retract": "extend",
                           "extend": "done"}.get(last[j]) == phase, "transition")
                    if phase == "retract":
                        order.append(j+1)
                    expected_pos = "1000" if phase == "extend" else "0"
                    check(left == right == expected_pos, "both sides must settle")
                last[j] = phase
        check(moving <= 1, "overlapping pairs")
    if mode in ("fault", "dropout"):
        check(last == ["stop", "fault"] + ["stop"] * 4, "fault location")
        check(k == (31 if mode == "fault" else 64), "fault time")
    else:
        check(last == ["done"] * 6 and k == 138, "completion")
        check(order == ([1, 2, 3, 4, 5, 6] if mode == "forward" else
                        [6, 5, 4, 3, 2, 1]), "order")
    print(f"PASS: {mode} ({k+1} steps)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--refresh", action="store_true", help="update offline examples")
    args = parser.parse_args()
    cc = os.environ.get("CC") or shutil.which("gcc") or shutil.which("clang")
    check(cc, "Install GCC or Clang and put it on PATH, or set CC.")
    OUT.mkdir(exist_ok=True)
    subprocess.run([str(build(cc, "tests/test.c"))], check=True)
    exe = build(cc, "examples/replay.c")
    check(subprocess.run([str(exe), "invalid"], capture_output=True).returncode == 2,
          "unknown mode should fail")
    page = ROOT / "docs" / "replay.html"
    original = html = page.read_text(encoding="utf-8")
    for name in SCENARIOS:
        result = subprocess.run([str(exe), name], check=True, capture_output=True,
                                encoding="ascii")
        data = result.stdout
        verify(data, name)
        (OUT / (name + ".csv")).write_bytes(data.encode("ascii"))
        marker = f'<script type="text/plain" id="{name}">'
        check(html.count(marker) == 1, "missing or duplicate example")
        a = html.index(marker) + len(marker)
        b = html.index("</script>", a)
        check("<" not in data, "invalid trace")
        html = html[:a] + data + html[b:]
    if args.refresh:
        page.write_bytes(html.encode("utf-8"))
    else:
        check(html == original, "replay data changed, inspect and run with --refresh")
    print("PASS: self-contained replay matches C output")


if __name__ == "__main__":
    main()
