#!/usr/bin/env python3
"""Finds an order of the game's functions in program memory that makes the program smaller.

A call to a function that sits within 4 KB takes 2 bytes, a call to one farther away takes 4
(the linker shortens them, -mrelax). The compiler puts the functions in an order of its own, and about
two thirds of the calls between functions are the long form then. This script reads which function
calls which, tries other orders (simulated annealing) and writes the best one as a linker script.
Only the places of the functions change, not one instruction of the game. About 700 bytes (2026-12-15).

  order.py TOOLBIN ELF MAP OUT.ld [SEED] [STEPS]
    TOOLBIN  the folder of avr-objdump and avr-ld
    ELF MAP  a build linked with -ffunction-sections and -Wl,-Map=MAP
    OUT.ld   the toolchain's own linker script with the function order written into it
  order.py --test   runs its own check

run.sh order runs it with 6 seeds and keeps the smallest build as ArduwarsFX/order.ld. The link settings
in ArduinoIDE/platform.local.txt name that file. An old order still works after the code changes, a
function it does not know lands behind the listed ones: make it again when program memory gets tight.
"""
import math, os, random, re, subprocess, sys

REACH = 4000   # a short call reaches 4,096 bytes, the linker keeps a margin


def quick(order, start, size, sites):
    """Calls that are in reach when every call is still long: the search's score."""
    pos = [0] * len(size)
    p = start
    for s in order:
        pos[s] = p
        p += size[s]
    return sum(1 for s, so, d, do in sites if -REACH <= pos[d] + do - pos[s] - so - 2 <= REACH)


def search(n, start, size, sites, seed, steps):
    rnd = random.Random(seed)
    cur = list(range(n))
    best, best_score = cur[:], quick(cur, start, size, sites)
    score, heat = best_score, 3.0
    cool = (0.05 / heat) ** (1 / (0.7 * steps))   # cold for the last third
    for _ in range(steps):
        a, b = rnd.randrange(n), rnd.randrange(n)
        if a == b:
            continue
        new = cur[:]
        if rnd.random() < 0.5:
            new[a], new[b] = new[b], new[a]
        else:
            new.insert(b, new.pop(a))
        q = quick(new, start, size, sites)
        if q >= score or rnd.random() < math.exp((q - score) / heat):
            cur, score = new, q
            if score > best_score:
                best, best_score = cur[:], score
        heat = max(0.05, heat * cool)
    return best, best_score


def read_build(toolbin, elf, mapfile):
    """The code sections (name, address, size) and the calls between them, sizes as before shortening."""
    text = open(mapfile).read()
    body = text[text.index('\n.text  '):text.index('\n.data  ')]
    secs = [(m.group(1), int(m.group(2), 16), int(m.group(3), 16))
            for m in re.finditer(r'^ (\.text\S*)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+) ', body, re.M)]
    secs = sorted((s for s in secs if s[2]), key=lambda s: s[1])

    def sec_of(a):
        for i, (_, at, n) in enumerate(secs):
            if at <= a < at + n:
                return i
        return None

    dis = subprocess.run([os.path.join(toolbin, 'avr-objdump'), '-d', elf], capture_output=True, text=True, check=True).stdout
    raw = []   # from section, offset, to section, offset, is short
    for line in dis.splitlines():
        m = re.match(r'\s+([0-9a-f]+):\t.*\t(call|jmp|rcall|rjmp)\t\S+\s*;\s*0x([0-9a-f]+)', line)
        if not m:
            continue
        a, t = int(m.group(1), 16), int(m.group(3), 16)
        s, d = sec_of(a), sec_of(t)
        if s is None or d is None or s == d:
            continue
        raw.append((s, a - secs[s][1], d, t - secs[d][1], m.group(2) in ('rcall', 'rjmp')))
    # Every short call between sections was long before the linker shortened it: put the 2 bytes back.
    short_at = [sorted(o for s, o, _, _, short in raw if short and s == i) for i in range(len(secs))]
    grown = lambda sec, off: off + 2 * sum(1 for o in short_at[sec] if o < off)
    size = [n + 2 * len(short_at[i]) for i, (_, _, n) in enumerate(secs)]
    sites = [(s, grown(s, so), d, grown(d, do)) for s, so, d, do, _ in raw]
    return secs, size, sites, sum(1 for r in raw if not r[4])


def write_script(toolbin, names, out):
    ld = subprocess.run([os.path.join(toolbin, 'avr-ld'), '--verbose', '-mavr5'], capture_output=True, text=True, check=True).stdout
    ld = ld.split('=' * 50)[1]
    mark = '    *(.text)\n'
    assert ld.count(mark) == 1, 'the linker script has no single *(.text) line'
    seen, lines = set(), ''
    for n in names:
        if n != '.text' and n not in seen:   # '.text' itself stays on the script's own line
            seen.add(n)
            lines += '    *(%s)\n' % n
    head = '/* Made by tools/order.py (./run.sh order): the toolchain\'s avr5 linker script with the functions in an order that keeps calls short. */\n'
    open(out, 'w').write(head + ld.replace(mark, lines + mark).lstrip('\n'))


def test():
    # 3 functions of 3,000 bytes, a calls c: only with c next to a the call is in reach
    size, sites = [3000, 3000, 3000], [(0, 10, 2, 0)]
    assert quick([0, 1, 2], 0, size, sites) == 0
    assert quick([0, 2, 1], 0, size, sites) == 1
    assert quick([2, 0, 1], 0, size, sites) == 1
    order, score = search(3, 0, size, sites, 1, 200)
    assert score == 1 and abs(order.index(0) - order.index(2)) == 1
    print('order.py: ok')


if __name__ == '__main__':
    if sys.argv[1:] == ['--test']:
        test()
        sys.exit(0)
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    toolbin, elf, mapfile, out = sys.argv[1:5]
    seed = int(sys.argv[5]) if len(sys.argv) > 5 else 1
    steps = int(sys.argv[6]) if len(sys.argv) > 6 else 600000
    secs, size, sites, long_now = read_build(toolbin, elf, mapfile)
    order, score = search(len(secs), secs[0][1], size, sites, seed, steps)
    write_script(toolbin, [secs[i][0] for i in order], out)
    print('order.py seed %d: %d functions, %d calls between them, long now %d, long in the new order about %d'
          % (seed, len(secs), len(sites), long_now, len(sites) - score))
