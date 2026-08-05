import sys
import os
import re

def check_file(path, patterns):
    if not os.path.exists(path):
        return []
    errors = []
    with open(path, 'r', encoding='utf-8', errors='ignore') as f:
        for i, line in enumerate(f, 1):
            for pat, msg in patterns:
                if re.search(pat, line):
                    errors.append(f"{path}:{i}: {msg} -> {line.strip()}")
    return errors

errors = []

# Rule 1 & 2 in src/ and lib/bsp_core/
for root, _, files in os.walk('src'):
    for f in files:
        p = os.path.join(root, f)
        errors.extend(check_file(p, [
            (r'BSP_PIN_', 'src/ cannot contain BSP_PIN_'),
            (r'lcd\.|TFT_|LovyanGFX|GxEPD', 'src/ cannot contain display driver symbols directly')
        ]))

for root, _, files in os.walk('lib/bsp_core'):
    for f in files:
        p = os.path.join(root, f)
        errors.extend(check_file(p, [
            (r'BSP_PIN_', 'lib/bsp_core/ cannot contain BSP_PIN_'),
            (r'lcd\.|TFT_|LovyanGFX|GxEPD', 'lib/bsp_core/ cannot contain display driver symbols directly')
        ]))

# Rule 3 in drivers
for d in ['lib/es8311', 'lib/es7210']:
    if os.path.exists(d):
        for root, _, files in os.walk(d):
            for f in files:
                p = os.path.join(root, f)
                errors.extend(check_file(p, [
                    (r'BSP_PIN_', 'drivers cannot contain BSP_PIN_'),
                    (r'bsp_pins\.h', 'drivers cannot include bsp_pins.h')
                ]))

if errors:
    print("Layering violations found:")
    for e in errors:
        print(" ", e)
    sys.exit(1)

print("Layering check PASS")
sys.exit(0)
