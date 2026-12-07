#!/usr/bin/env python3
import re
import subprocess
import sys
from pathlib import Path

if len(sys.argv) != 3:
    raise SystemExit("usage: write-input-rule.py USER REMOTE_ADDRESS")
user, address = sys.argv[1:]
if not re.fullmatch(r"[a-zA-Z_][a-zA-Z0-9_.-]*", user):
    raise SystemExit("invalid user")
if not re.fullmatch(r"(?i)([0-9a-f]{2}:){5}[0-9a-f]{2}", address):
    raise SystemExit("invalid Bluetooth address")

rule = (
    '# VoCoType Xiaomi Remote: permit only the selected remote for the current user.\n'
    f'ACTION=="add|change", SUBSYSTEM=="input", KERNEL=="event*", '
    f'ATTRS{{id/vendor}}=="2717", ATTRS{{id/product}}=="32b8", '
    f'ATTRS{{uniq}}=="{address.lower()}", OWNER="{user}", MODE="0660"\n'
)
path = Path("/etc/udev/rules.d/99-vocotype-xiaomi-input.rules")
path.write_text(rule)
path.chmod(0o644)
subprocess.run(["udevadm", "control", "--reload-rules"], check=True)
subprocess.run(["udevadm", "trigger", "--action=change", "--subsystem-match=input"], check=True)
print(path)
