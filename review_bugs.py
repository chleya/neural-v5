#!/usr/bin/env python3
"""Neural-v5 Code Review"""

import os
import re

issues = {'critical': [], 'warning': [], 'info': []}

files = ['neural_v5.c', 'neural_v5_core.c', 'neural_v5_feature.c', 
         'neural_v5_update.c', 'v5_main.c']

workspace = 'C:/Users/Administrator/.openclaw/workspace/neural_v5'

for fname in files:
    path = os.path.join(workspace, fname)
    if os.path.exists(path):
        with open(path, 'r', encoding='utf-8', errors='ignore') as f:
            for i, line in enumerate(f, 1):
                # Critical: acosf without safe wrapper
                if 'acosf(' in line and 'v5_safe_acosf' not in line:
                    issues['critical'].append((fname, i, 'acosf without safe wrapper'))
                # Warning: float comparison
                if re.search(r'[a-zA-Z_]+\s*==\s*[0-9]+\.', line):
                    issues['warning'].append((fname, i, 'Float == comparison'))
                # Magic numbers
                magic = re.search(r'=\s*(0\.\d+|1\.\d+|2\.\d+)', line)
                if magic and 'const' not in line and '#define' not in line:
                    issues['info'].append((fname, i, magic.group(1)))

print('='*60)
print('Neural-v5 Code Review - Bug Hunting')
print('='*60)

c = len(issues['critical'])
w = len(issues['warning'])
print('\nCRITICAL: ' + str(c))
for f, l, m in issues['critical'][:5]:
    print('  ' + f + ':' + str(l) + ' - ' + m)

print('\nWARNINGS: ' + str(w))
for f, l, m in issues['warning'][:5]:
    print('  ' + f + ':' + str(l) + ' - ' + m)

print('\nMagic numbers: ' + str(len(issues['info'])))
print('='*60)
