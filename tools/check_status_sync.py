import sys
import os
import re

boards_dir = 'boards'
if not os.path.exists(boards_dir):
    print("No boards dir yet")
    sys.exit(0)

errors = []
for b in os.listdir(boards_dir):
    bpath = os.path.join(boards_dir, b)
    if not os.path.isdir(bpath):
        continue
    pins_file = os.path.join(bpath, 'bsp_pins.h')
    sources_file = os.path.join(bpath, 'docs', 'SOURCES.md')

    if os.path.exists(pins_file):
        with open(pins_file, 'r', encoding='utf-8', errors='ignore') as f:
            for i, line in enumerate(f, 1):
                if '#define' in line and '[DOC]' in line:
                    if not re.search(r'//.*[a-zA-Z0-9]', line):
                        errors.append(f"{pins_file}:{i}: [DOC] item missing source reference")

if errors:
    print("Status sync violations found:")
    for e in errors:
        print(" ", e)
    sys.exit(1)

print("Status sync check PASS")
sys.exit(0)
