#!/usr/bin/env python3
"""Count HUD placement jumps in a log made with RECOMP_HUD_TRACE=2.

Per element of the HUD's layout (src/hud_place.h: 00-4F the game's layout
entries, 50 "Loading...", 52 the course meter, 60-7F points on their way
between two entries; 51, drops on the lens, come and go and do not count):
"torn" is a frame that drew its parts with different offsets, a "jump" a
frame that drew it elsewhere than the frame before -- both by more than a
quarter of the way from the middle to the edge. Exit code 1 if any. (For one
player: in split screen both HUDs log the same entries and all read torn.)
Usage: python tools/hud_flicker.py stderr.txt [-v]     (-v: every element)
"""
import collections, re, sys

MOVING = range(0x60, 0x80)      # several can be up at once, each its own line

def frames(path):
    cur = None
    for line in open(path, errors='replace'):
        m = re.search(r'\+\s*([\d.]+) \w+\s+\[HUD\] (.*)', line)
        if not m:
            continue
        body = m.group(2)
        if body.startswith('frame'):
            if cur:
                yield cur
            cur = (int(body.split()[1]), float(m.group(1)), collections.defaultdict(list))
        elif cur:
            e = re.match(r'element (\w+) box \S+ x \S+ shift ([-+]\d+\.\d+)\.\.([-+]\d+\.\d+)', body)
            if e and e.group(1) not in ('51', '80'):    # 80: 2D of other screens
                cur[2][int(e.group(1), 16)].append((float(e.group(2)), float(e.group(3))))
    if cur:
        yield cur

def main():
    fs = list(frames(sys.argv[1]))
    limit = 0.25 * max((abs(s) for _, _, el in fs for p in el.values() for q in p for s in q), default=0)
    seen, torn, jump, first, last = (collections.Counter(), collections.Counter(), collections.Counter(), {}, {})
    for no, t, el in fs:
        for e, now in el.items():
            seen[e] += 1
            bad = any(hi - lo > limit for lo, hi in now)
            torn[e] += bad
            old = last.get(e)
            moved = False
            if old and no - old[0] <= 2 and not (e in MOVING and len(now) > len(old[1])):
                moved = any(min(max(abs(a - c), abs(b - d)) for c, d in old[1]) > limit for a, b in now)
            jump[e] += moved
            if bad or moved:
                first.setdefault(e, t)
            last[e] = (no, now)
    print(f'frames {len(fs)}, jumps {sum(jump.values())}, torn {sum(torn.values())}')
    for e in sorted(seen):
        if '-v' in sys.argv or jump[e] or torn[e]:
            print(f'  element {e:02X}: {seen[e]} frames, {jump[e]} jumps, {torn[e]} torn'
                  + (f', first at {first[e]:.2f}s' if e in first else ''))
    return 1 if sum(jump.values()) + sum(torn.values()) else 0

if __name__ == '__main__':
    sys.exit(main())
