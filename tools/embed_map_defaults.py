#!/usr/bin/env python3
"""Bake your in-game edits into the source (tables/map_defaults.c), so they are part of the game (a file of the same name on the card still wins).

Usage: python3 embed_map_defaults.py main.c DIR [DIR ...]
       python3 embed_map_defaults.py --check main.c DIR     (only compares the files with what is built in; writes nothing)
  main.c = the game's main.c; the tables themselves are in tables/map_defaults.c next to it (that file can be given too)
  DIR = folders holding any of these (copied off the card, ux0:data/bbpsx/):
    panels_<map>.txt    (PANEL EDITOR)
    texswap_<map>.txt   (TEXTURE EDITOR)
    objedit_<map>.txt   (OBJECT EDITOR: moved / copied / deleted objects)
    enemies_<map>.txt   (ENEMY PLACER)
  A leading 'xxxxxxxx-' upload prefix and a browser's ' (1)' / '(1)' on the name are ignored.
What is baked in already is kept; a file given here replaces that map's entry of its kind. An EMPTY file removes it.
Re-run any time; it only rewrites the block between BEGIN/END MAP DEFAULTS. Standard library only."""
import re, sys, os, glob

KINDS = (("panels", "PAN_DEF"), ("texswap", "TSW_DEF"), ("objedit", "OBJ_DEF"), ("enemies", "ENM_DEF"))
CHECK = len(sys.argv) > 1 and sys.argv[1] == '--check'
args = sys.argv[2:] if CHECK else sys.argv[1:]
if len(args) < 2: print(__doc__); sys.exit(1)
src, dirs = args[0], args[1:]
A, B = '// BEGIN MAP DEFAULTS', '// END MAP DEFAULTS'
s = open(src).read()
if A not in s:
    src = os.path.join(os.path.dirname(os.path.abspath(src)), 'tables', 'map_defaults.c'); s = open(src).read()
a = s.index(A); b = s.index(B) + len(B); block = s[a:b]

def unc(lit):
    return lit.encode('latin1', 'replace').decode('unicode_escape')
tables, order = {}, []
for tm in re.finditer(r'static const char \*const (\w+)\[\]\[2\] = \{\n(.*?)    \{ NULL, NULL \} \};', block, re.S):      # (an empty table has nothing between its two lines)
    name = tm.group(1); order.append(name); ent = {}
    for em in re.finditer(r'    \{ "([^"]+)",\n((?:      "(?:[^"\\]|\\.)*"\n)*)    \},', tm.group(2) + '\n'):
        lines = [unc(l.strip()[1:-1]) for l in em.group(2).split('\n') if l.strip()]
        ent[em.group(1)] = [l.rstrip('\n') for l in ''.join(lines).split('\n') if l.strip()]
    tables[name] = ent
for _, t in KINDS:
    if t not in tables: tables[t] = {}; order.append(t)

changed = []
for d in dirs:
    for p in sorted(glob.glob(os.path.join(os.path.expanduser(d), '*'))):
        bn = os.path.basename(p); bn = re.sub(r'^[0-9a-f]{8}-', '', bn); bn = re.sub(r'\s*\(\d+\)(?=\.txt$)', '', bn)
        m = re.match(r'^(panels|texswap|objedit|enemies)_(.+)\.txt$', bn)
        if not m: continue
        t = dict(KINDS)[m.group(1)]
        lines = [l.strip() for l in open(p, encoding='utf-8', errors='ignore').read().replace('\r', '').split('\n') if l.strip()]
        if CHECK:
            have = tables[t].get(m.group(2))
            st = 'same as built in' if have == lines else ('NOT BUILT IN' if have is None else 'DIFFERENT from built in (%d lines here, %d built in)' % (len(lines), len(have)))
            if lines and not all(re.match(r'^[-+0-9. A-Za-z_]+$', l) for l in lines): st += '  (DAMAGED: not plain lines)'
            changed.append('%-34s %s' % (bn, st)); continue
        if lines: tables[t][m.group(2)] = lines; changed.append('%s %s (%d lines)' % (m.group(1), m.group(2), len(lines)))
        elif m.group(2) in tables[t]: del tables[t][m.group(2)]; changed.append('%s %s removed' % (m.group(1), m.group(2)))

if CHECK:
    for c in changed: print('  ' + c)
    sys.exit(0)
def esc(l): return l.replace('\\', '\\\\').replace('"', '\\"')
out = [A + ' (written by embed_map_defaults.py: the panels / texswap / objedit / enemies files baked into the game; a file in ux0:data/bbpsx/ still wins)']
for name in order:
    out.append('static const char *const %s[][2] = {' % name)
    for k in sorted(tables[name]):
        out.append('    { "%s",' % k)
        for l in tables[name][k]: out.append('      "%s\\n"' % esc(l))
        out.append('    },')
    out.append('    { NULL, NULL } };')
out.append(B)
open(src, 'w').write(s[:a] + '\n'.join(out) + s[b:])
for c in changed: print('  baked: ' + c)
print('in the game now: ' + ', '.join('%s %d maps' % (n, len(tables[n])) for n in order))
