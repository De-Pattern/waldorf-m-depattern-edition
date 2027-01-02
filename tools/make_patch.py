#!/usr/bin/env python3
"""Attaches the code in src/ to the 1.11 images of the host and the DSP and writes the patch file.

make_patch.py hooks  LAYOUT.json OUT.S                       the site instructions and veneers
make_patch.py script LAYOUT.json OUT.ld OBJECT... [--first MAP LIST]   the linker script: every section at its
                                                             place. Without a first link, one for that link
make_patch.py patch  LAYOUT.json PATCH.elf OUT.wmpatch       the patch of one image
make_patch.py join   OUT.wmpatch PART.wmpatch...             the patch file: the patches of both images in one
make_patch.py stamp  IMAGE.bin                               fills in the CRC of a DSP image that is built whole

LAYOUT.json (patch_layout.json in src/ and src/dsp/) lists the sites in a 1.11 image where the code attaches, the ranges that no
path reaches once it does, and the addresses of the 1.11 functions and data the code uses. A site is one of:

  jump     a branch to our function
  call     a call of our function
  wrap     our functions run before and after the function that starts at the site
  filter   our function runs first; when it returns non-zero, the function at the site does not run
  insert   a call of our function before the instructions at the site
  asm      other instructions
  word     another data word

Instructions of 1.11 that have to move are not in the patch: the patcher copies them within the owner's file.
"""
import argparse
import base64
import json
import re
import subprocess
import sys
import zlib
from itertools import groupby
from pathlib import Path
from typing import NamedTuple

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from patcher import FORMAT, IMAGES

HOST_RAM_END = 0x20028000
HOST_MAIN_STACK_BYTES = 2048
HOST_STOCK_BSS_END = 0x20017428
# The C library's heap starts at the end of the RAM 1.11 uses; only rand() allocates, once.
HOST_LIBC_HEAP_BYTES = 256
# The part of the DSP's DTCM RAM that 1.11 never writes.
DSP_FREE_DTCM = 0x20016000
DSP_FREE_DTCM_END = 0x20018000
# The DSP's ITCM RAM, unused in 1.11. Nothing goes to address 0, which is a null pointer.
DSP_ITCM = 0x00000020
DSP_ITCM_END = 0x00004000


class Build(NamedTuple):
    """How our code goes into an image."""
    cpu: tuple              # assembler lines that name the processor
    ram: tuple              # the start and the end of FEATURE_RAM
    itcm: tuple = None      # the start and the end of the RAM for ITCM_CODE
    uses_fp: bool = False   # our code changes floating-point registers
    fills_gaps: bool = True # our code goes into the code no path reaches any more; otherwise all of it is after the image
    align: int = 4          # of the code after the image


BUILDS = {
    'host': Build(('.cpu cortex-m4',),
                  (HOST_STOCK_BSS_END + HOST_LIBC_HEAP_BYTES, HOST_RAM_END - HOST_MAIN_STACK_BYTES)),
    # After the image there is more room than our code needs, and whole cache lines are faster.
    'dsp': Build(('.cpu cortex-m7', '.fpu fpv5-sp-d16'), (DSP_FREE_DTCM, DSP_FREE_DTCM_END), (DSP_ITCM, DSP_ITCM_END),
                 uses_fp=True, fills_gaps=False, align=32),
}
BRANCH_BYTES = 4
SAVED_FRAME = ('r0', 'r1', 'r2', 'r3', 'ip', 'lr')
# The floating-point registers a function may change.
FP_SCRATCH = tuple(f's{n}' for n in range(16))
# In the version text of the DSP code: replaced by the CRC of the code.
BUILD_CRC = b'########'


def die(message):
    sys.exit(f'make_patch: {message}')


def load_layout(path):
    """The layout, its addresses as numbers."""
    layout = json.loads(Path(path).read_text())
    for s in layout['sites']:
        s.update({k: int(s[k], 16) for k in ('address', 'resume', 'skip') if s.get(k)})
    layout['gaps'] = [[int(a, 16) for a in g] for g in layout['gaps']]
    layout['moved'] = [[int(a, 16) for a in g] for g in layout.get('moved', [])]
    layout['symbols'] = {n: int(a, 16) for n, a in layout['symbols'].items()}
    return layout


def save_layout(path, layout):
    address = '{:#010x}'.format
    layout = dict(layout)
    layout['sites'] = [{k: address(v) if k in ('address', 'resume', 'skip') and v else v for k, v in s.items()}
                       for s in layout['sites']]
    layout['gaps'] = [[address(a) for a in g] for g in layout['gaps']]
    layout['moved'] = [[address(a) for a in g] for g in layout.get('moved', [])]
    layout['symbols'] = {n: address(a) for n, a in layout['symbols'].items()}
    rows = lambda items: ',\n'.join('  ' + json.dumps(i) for i in items)
    Path(path).write_text('{\n "image": ' + json.dumps(layout['image']) + ',\n "firmware": ' + json.dumps(layout['firmware']) + ',\n "sites": [\n' + rows(layout['sites'])
                          + '\n ],\n "gaps": [\n' + rows(layout['gaps']) + '\n ],\n "moved": [\n' + rows(layout['moved']) + '\n ],\n "symbols": {\n'
                          + ',\n'.join(f'  {json.dumps(n)}: {json.dumps(a)}' for n, a in layout['symbols'].items())
                          + '\n },\n "functions": ' + json.dumps(layout['functions']) + '\n}\n')


def called_by(prefix, objects):
    """The names the objects use and do not define."""
    used, defined = set(), set()
    for line in subprocess.check_output([prefix + 'nm', *objects], text=True).splitlines():
        words = line.split()
        if len(words) == 2 and words[0] == 'U':
            used.add(words[1])
        elif len(words) == 3:
            defined.add(words[2])
    return used - defined


def moved_to(layout, address):
    """Where code of 1.11 runs: its place in the ITCM RAM, counted from moved_code, or None. features_run copies the ranges
    of "moved" there, one after the other (src/dsp/moved_code.cpp)."""
    at = 0
    for start, end in layout['moved']:
        if start <= address < end:
            return at + address - start
        at += end - start
    return None


# ---- the site instructions and veneers ----

def load_argument(k, arg, fp_bytes):
    """Loads argument K: a register, rN+OFFSET, the word at [rN+OFFSET] or a number. The stack holds FP_BYTES of
    floating-point registers, then SAVED_FRAME."""
    m = re.match(r'(\[?)(r\d+|ip|lr|sl|fp|sp)(?:\+(\w+))?\]?$', arg)
    if not m:
        return [f'\tmov.w\tr{k}, #{arg}'] if int(arg, 0) < 256 else [f'\tmovw\tr{k}, #{arg}']
    word, source, offset = m[1], m[2], int(m[3] or '0', 0)
    out = []
    if source in SAVED_FRAME:
        out = [f'\tldr\tr{k}, [sp, #{fp_bytes + 4 * SAVED_FRAME.index(source)}]']
        source = f'r{k}'
    elif source == 'sp':
        offset += fp_bytes + 4 * len(SAVED_FRAME)
    if word:
        return out + [f'\tldr\tr{k}, [{source}, #{offset}]']
    if offset:
        return out + [f'\tadd.w\tr{k}, {source}, #{offset}']
    return out or [f'\tmov\tr{k}, {source}']


def fp_runs(registers):
    """The register lists of the vpush instructions for some s registers: each has consecutive ones."""
    numbers = sorted(int(r[1:]) for r in registers)
    runs = [[n for _, n in run] for _, run in groupby(enumerate(numbers), lambda p: p[1] - p[0])]
    return [f'{{s{run[0]}-s{run[-1]}}}' if len(run) > 1 else f'{{s{run[0]}}}' for run in runs]


def keeping(registers, stack_words, target):
    """A call of TARGET that keeps REGISTERS and passes on the arguments on the stack, with the stack at a multiple of 8
    bytes."""
    core = ', '.join([*(r for r in registers if r not in FP_SCRATCH), 'lr'])
    fp = fp_runs(r for r in registers if r in FP_SCRATCH)
    saved = len(registers) + 1
    pad = (saved + stack_words) % 2
    # Each push moves the next argument word to the same offset.
    argument = [f'\tldr\tip, [sp, #{4 * (saved + pad + stack_words - 1)}]', '\tpush\t{ip}']
    extra = pad + stack_words
    return ([f'\tpush\t{{{core}}}'] + [f'\tvpush\t{run}' for run in fp] + ['\tsub\tsp, #4'] * pad + argument * stack_words
            + [f'\tbl\t{target}'] + ([f'\tadd\tsp, #{4 * extra}'] if extra else []) + [f'\tvpop\t{run}' for run in reversed(fp)]
            + [f"\tpop\t{{{core.replace('lr', 'pc')}}}"])


def make_hooks(args):
    layout = load_layout(args.layout)
    build = BUILDS[layout['image']]
    out = ['@ Generated by tools/make_patch.py hooks: the instructions at each site and the veneers.',
           '\t.syntax unified', *('\t' + line for line in build.cpu), '\t.thumb', '']
    # Around a call of ours that 1.11 does not expect, every floating-point register our code may change is kept.
    save, restore = ([f'\t{op}\t{run}' for run in fp_runs(FP_SCRATCH if build.uses_fp else ())] for op in ('vpush', 'vpop'))
    fp_bytes = 4 * len(FP_SCRATCH) if build.uses_fp else 0
    for s in layout['sites']:
        a = s['address']
        v = f'veneer_{a:08x}'
        site = [f'\t.section .site.{a:08x}, "ax", %progbits']
        veneer = [f'\t.section .text.{v}, "ax", %progbits', '\t.balign 4', f'\t.thumb_func', f'{v}:']
        if s['kind'] in ('jump', 'call'):
            target = s['hook']
            if s['keep']:
                veneer += keeping(s['keep'], s.get('stack_words', 0), target)
                target = v
            elif s.get('far'):
                # The ITCM RAM is out of the reach of a branch in the flash.
                veneer += [f'\tldr.w\tpc, ={target}', '\t.ltorg']
                target = v
            else:
                veneer = []
            site += [f"\t{'bl' if s['kind'] == 'call' else 'b.w'}\t{target}"]
            if s.get('resume'):
                left = s['resume'] - a - BRANCH_BYTES
                if left > 2 * 2:
                    site += [f"\tb.n\t. + {left}"]
                else:
                    site += ['\tnop'] * (left // 2)
        elif s['kind'] == 'wrap':
            site += [f'\tb.w\t{v}'] + ['\tnop'] * ((s['bytes'] - BRANCH_BYTES) // 2)
            veneer += ['\tpush\t{r0-r3, ip, lr}', *save, f"\tbl\t{s['before']}", *restore, '\tpop\t{r0-r3, ip, lr}',
                       '\tpush\t{ip, lr}', f'\tbl\t{v}_stock', f'\tpush\t{{r0, r1}}', *save, f"\tbl\t{s['after']}",
                       *restore, '\tpop\t{r0, r1}', '\tpop\t{ip, pc}',
                       '\t.thumb_func', f'{v}_stock:', f'{v}_copy:', f"\t.space\t{s['bytes']}",
                       f"\tb.w\tstock_{a:08x} + {s['bytes']}"]
        elif s['kind'] == 'filter':
            site += [f'\tb.w\t{v}'] + ['\tnop'] * ((s['bytes'] - BRANCH_BYTES) // 2)
            veneer += ['\tpush\t{r0-r3, ip, lr}', *save, f"\tbl\t{s['hook']}", *restore, '\tcmp\tr0, #0',
                       '\tpop.w\t{r0-r3, ip, lr}',
                       '\tit\tne', '\tbxne\tlr',
                       f'{v}_copy:', f"\t.space\t{s['bytes']}", f"\tb.w\tstock_{a:08x} + {s['bytes']}"]
        elif s['kind'] == 'insert':
            site += [f'\tb.w\t{v}'] + ['\tnop'] * ((s['bytes'] - BRANCH_BYTES) // 2)
            veneer += [f'\tpush\t{{{", ".join(SAVED_FRAME)}}}', *save]
            for k, arg in enumerate(s['args']):
                veneer += load_argument(k, arg, fp_bytes)
            veneer += [f"\tbl\t{s['hook']}", *restore]
            if s['skip']:
                veneer += ['\tcmp\tr0, #0']
            veneer += [f'\tpop.w\t{{{", ".join(SAVED_FRAME)}}}']
            if s['skip']:
                veneer += [f"\tbne.w\tstock_{s['skip']:08x}"]
            veneer += [f'{v}_copy:', f"\t.space\t{s['bytes']}", f"\tb.w\tstock_{a:08x} + {s['bytes']}"]
        elif s['kind'] == 'asm':
            site += ['\t' + t.strip() for t in s['text'].split(';')]
            veneer = []
        elif s['kind'] == 'entry':
            # Code that runs from the ITCM RAM: who calls it in the flash is sent there. The copy gets these bytes back.
            site += [f'\tldr.w\tpc, [pc, #0]', f'\t.word\tmoved_{a:08x}']
            veneer += [f'{v}_copy:', f"\t.space\t{s['bytes']}"]
        elif s['kind'] == 'word':
            site += [f"\t.word\t{s['value']}"]
            veneer = []
        if moved_to(layout, a) is not None and s['kind'] in ('call', 'insert'):
            # The flash cannot reach the veneer, and nothing runs here: moved_code.cpp sends the copy of this branch there.
            site[1] = f"\t.short\t0xf000, {0xd000 if s['kind'] == 'call' else 0x9000:#x}"
            veneer.insert(1, f'\t.global\t{v}')
        out += site + veneer + ['']
    if layout['moved']:
        out += ['\t.section .rodata.moved_code, "a", %progbits', '\t.balign 4', '\t.global moved_ranges, moved_entries, moved_end', 'moved_ranges:']
        out += [f'\t.word\t{start:#x}, {end - start}' for start, end in layout['moved']]
        out += ['moved_entries:'] + [f"\t.word\tveneer_{s['address']:08x}_copy, moved_{s['address']:08x}"
                                     for s in layout['sites'] if s['kind'] == 'entry'] + ['moved_end:', '']
    Path(args.out).write_text('\n'.join(out) + '\n')


# ---- the linker script ----

def sections_of(prefix, path):
    out = []
    for line in subprocess.check_output([prefix + 'readelf', '-SW', path], text=True).splitlines():
        m = re.match(r'\s*\[\s*\d+\]\s+(\S+)\s+(\S+)\s+[0-9a-f]+\s+[0-9a-f]+\s+([0-9a-f]+)\s+\S+\s+(\S+)\s+\d+\s+\d+\s+(\d+)', line)
        if m and 'A' in m[4] and int(m[3], 16):
            out.append((m[1], m[2], int(m[3], 16), int(m[5])))
    return out


def in_itcm(args):
    """The functions of itcm.txt, beside the layout, which run from the ITCM RAM: those that the processor would wait for."""
    path = Path(args.layout).with_name('itcm.txt')
    return [line.split()[0] for line in path.read_text().splitlines() if line and line[0] != '#'] if path.exists() else []


CACHE_WAY = 0x2000      # the instruction cache of the DSP: 16 KiB in two ways


def places_in_cache(args, code, start):
    """The functions of cache_places.txt, beside the layout, lie where the search put them (tests/emulation/cache_places.py):
    what runs together then does not share lines of the instruction cache, neither with itself nor with 1.11. The gaps between
    them take other code and constants."""
    path = Path(args.layout).with_name('cache_places.txt')
    if not args.first or not path.exists():
        return []
    sizes = {name: size for size, name, _ in code}
    for member in args.objects:
        sizes.update({f'*/{Path(member).name}(.text)': size + 3 & ~3
                      for name, _, size, _ in sections_of(args.prefix, member) if name == '.text'})
    wanted = {}
    for line in path.read_text().splitlines():
        if line and line[0] != '#':
            offset, name = line.split()
            if name in sizes and name not in in_itcm(args):
                wanted[name] = int(offset)
    others = sorted(((size, name, align) for size, name, align in code if name not in wanted and 'libgcc' not in name and name not in in_itcm(args)), reverse=True)
    lines, at = [], start
    while wanted:
        name = min(wanted, key=lambda n: (wanted[n] - at) % CACHE_WAY)
        place = at + (wanted.pop(name) - at) % CACHE_WAY
        for other in list(others):
            size, filler, align = other
            first = at + -at % max(align, 4)
            if first + size <= place:
                lines.append(f'\t\t{filler}')
                at = first + size
                others.remove(other)
        lines += [f'\t\t. = {place - start:#x};', f'\t\t{name}']
        at = place + sizes[name]
    return lines


def make_script(args):
    """Places code sections in the reclaimed ranges, the largest first and each where the least room is left, and the rest
    after the image; for the DSP all of them after the image. The map of a first link has the parts of the compiler's
    library the code needs, and LIST is its report of the sections nothing uses."""
    layout = load_layout(args.layout)
    target, build = IMAGES[layout['image']], BUILDS[layout['image']]
    dropped = set()
    code, left = [], 0
    if args.first:
        linked, report = (Path(p).read_text() for p in args.first)
        dropped = set(re.findall(r"unused section '(\S+)'", report))
        for size, member in re.findall(r'(?m)^ \.text +0x0*[1-9a-f][0-9a-f]* +(0x[0-9a-f]+) \S*libgcc\.a\((\S+)\)$', linked):
            code.append((int(size, 16) + 3 & ~3, f'*libgcc.a:{member}(.text)', 4))
    for path in args.objects:
        for name, kind, size, align in sections_of(args.prefix, path):
            if name in dropped:
                continue
            if name.startswith(('.text.', '.rodata.')) and kind == 'PROGBITS':
                # With its file: static functions of two files may have one name.
                code.append((size + 3 & ~3, f'*/{Path(path).name}({name})', align))
            if name == '.data' or name.startswith(('.data.', '.init_array')):
                die(f'{path}: {name}: the patch has no initialised data and no constructors')
            if name == '.itcm_text':
                left += size
    gaps = [[s, (e & ~3) - s, []] for s, e in layout['gaps'] if build.fills_gaps]
    ends = {g[0]: g[0] + g[1] for g in gaps}

    def room_after(gap, size, align):
        start = ends[gap[0]] - gap[1]
        return gap[1] - size - (-start % align)

    for size, name, align in sorted(code, reverse=True):
        fits = [g for g in gaps if room_after(g, size, align) >= 0]
        if fits and args.first:
            g = min(fits, key=lambda g: room_after(g, size, align))
            g[1] = room_after(g, size, align)
            g[2].append(name)
        else:
            left += size
    if args.first:
        free = target.limit - target.base - layout['firmware']['image_bytes'] - left
        print(f"{layout['image']}: {sum(size for size, *_ in code)} bytes of code and constants; {sum(g[1] for g in gaps)} reclaimed bytes "
              f"and {free} after the image left")
    end = target.base + layout['firmware']['image_bytes']
    functions = set(layout['functions'])
    lines = ['/* Generated by tools/make_patch.py script: this project\'s code at its places in the 1.11 image. */',
             'OUTPUT_ARCH(arm)']
    # 1.11 has some of the compiler's library too; what it has is not linked again.
    used = called_by(args.prefix, args.objects)
    lines += [f'{n} = {a | (1 if n in functions else 0):#x};' for n, a in layout['symbols'].items() if n in used]
    # The veneers' branches back into stock code: absolute symbols, so the linker needs no stock section.
    lines += [f"stock_{a:08x} = {a | 1:#x};" if moved_to(layout, a) is None else f'stock_{a:08x} = moved_code + {moved_to(layout, a) | 1};' for a in sorted(
        {s['address'] for s in layout['sites']} | {s['skip'] for s in layout['sites'] if s.get('skip')})]
    lines += [f"moved_{s['address']:08x} = moved_code + {moved_to(layout, s['address']) | 1};" for s in layout['sites'] if s['kind'] == 'entry']
    lines += ['SECTIONS', '{']
    lines += [f"\t.site.{s['address']:08x} {s['address']:#x} : {{ KEEP(*(.site.{s['address']:08x})) }}" for s in layout['sites']]
    for i, ((start, _, names), (_, limit)) in enumerate(zip(gaps, layout['gaps'])):
        if names:
            lines += [f'\t.gap{i} {start:#x} : {{ {" ".join(names)} }}',
                      f'\tASSERT(ADDR(.gap{i}) + SIZEOF(.gap{i}) <= {limit:#x}, "code runs past the reclaimed range at {start:#x}")']
    tail = end + build.align - 1 & -build.align
    # A section goes to the first pattern that names it: those of the ITCM RAM come before all of .text.
    if build.itcm:
        start, stop = build.itcm
        lines += [f'\t.itcm {start:#x} : AT(tail_end) {{', '\t\titcm_start = .;', '\t\t*(.itcm_text)', *(f'\t\t{n}' for n in in_itcm(args)), '\t\t. = ALIGN(4);',
                  '\t\titcm_end = .;', '\t}', '\titcm_load = LOADADDR(.itcm);',
                  # As far from a multiple of 8 as in the flash.
                  f"\tmoved_code = ALIGN(itcm_end, 8) + {layout['moved'][0][0] % 8 if layout['moved'] else 0};",
                  f"\tASSERT(moved_code + {sum(e - s for s, e in layout['moved'])} <= {stop:#x}, \"the ITCM RAM is full\")"]
    lines += [f'\t.tail {tail:#x} : {{', *places_in_cache(args, code, tail), '\t\t*(.text .text.*)', '\t\t*(.rodata .rodata.*)',
              '\t\t. = ALIGN(4);', '\t\ttail_end = .;', '\t}']
    start, stop = build.ram
    lines += [*([f"\tASSERT(tail_end{' + SIZEOF(.itcm)' if build.itcm else ''} <= {target.limit:#x}, \"the image is too long\")"]
                if args.first else []),
              f'\t.feature_ram {start:#x} (NOLOAD) : {{',
              '\t\tfeature_ram_start = .;', '\t\t*(.feature_ram .bss .bss.* COMMON)', '\t\t. = ALIGN(4);',
              '\t\tfeature_ram_end = .;', '\t}',
              f'\tASSERT(feature_ram_end <= {stop:#x}, "FEATURE_RAM is full")',
              '\t/DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) }', '}']
    Path(args.out).write_text('\n'.join(lines) + '\n')


# ---- the patch file ----

def with_build_crc(parts):
    """The DSP answers a version query with the CRC-32 of its code (src/dsp/version.cpp): fills it in. PARTS are the
    pieces of code, one of which has the text."""
    if sum(p.count(BUILD_CRC) for p in parts) != 1:
        die('the DSP code has no place for its CRC, or more than one')
    crc = b'%08x' % zlib.crc32(b''.join(parts))
    return [p.replace(BUILD_CRC, crc) for p in parts]


def stamp_image(args):
    path = Path(args.image)
    path.write_bytes(with_build_crc([path.read_bytes()])[0])


def make_patch(args):
    """The patch of one image: what to write, and what to copy within the owner's file."""
    layout = load_layout(args.layout)
    target = IMAGES[layout['image']]
    names = {}
    for line in subprocess.check_output([args.prefix + 'nm', args.elf], text=True).splitlines():
        value, _, name = line.split()[-3:]
        names[name] = int(value, 16) & ~1
    writes = []
    for line in subprocess.check_output([args.prefix + 'readelf', '-SW', args.elf], text=True).splitlines():
        m = re.match(r'\s*\[\s*\d+\]\s+(\S+)\s+PROGBITS\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+\S+\s+\w*A', line)
        if m and int(m[4], 16):
            a, offset, size = (int(m[i], 16) for i in (2, 3, 4))
            # The image holds the ITCM code behind ours; features_run loads it from there.
            writes.append((names['itcm_load'] if m[1] == '.itcm' else a, Path(args.elf).read_bytes()[offset:offset + size], m[1]))
    writes.sort()
    for (a, d, n), (b, _, m) in zip(writes, writes[1:]):
        if a + len(d) > b:
            die(f'{n} and {m} overlap')
    for s in layout['sites']:
        size = next((len(d) for a, d, _ in writes if a == s['address']), 0)
        if size != s['bytes']:
            die(f"site {s['address']:#x}: {size} bytes for {s['bytes']}")
    # Of a veneer in the ITCM RAM: where the image holds it.
    in_image = lambda a: a if a >= target.base else names['itcm_load'] + a - names['itcm_start']
    copies = [{'to': in_image(names[f"veneer_{s['address']:08x}_copy"]), 'from': s['address'], 'bytes': s['bytes']}
              for s in layout['sites'] if s['kind'] in ('wrap', 'filter', 'insert', 'entry')]
    end = max(target.base + layout['firmware']['image_bytes'], max(a + len(d) for a, d, _ in writes))
    if layout['image'] == 'dsp':
        writes = [(a, d, n) for (a, _, n), d in zip(writes, with_build_crc([d for _, d, _ in writes]))]
    gaps = sum(len(d) for _, d, n in writes if n.startswith('.gap'))
    tail = sum(len(d) for _, d, n in writes if n in ('.tail', '.itcm'))
    room = sum(e - s for s, e in layout['gaps'])
    print(f"{layout['image']}: {len(layout['sites'])} sites; {gaps} of {room} reclaimed bytes and {tail} of "
          f"{target.limit - target.base - layout['firmware']['image_bytes']} after the image used")
    save_patch(args.out, args.version, {layout['image']: {
        'firmware': layout['firmware'], 'image_bytes': end - target.base, 'copies': copies,
        'writes': [{'address': a, 'data': base64.b64encode(d).decode()} for a, d, _ in writes]}})


def save_patch(path, version, images):
    patch = {'format': FORMAT, 'name': 'Depattern fw for the Waldorf M', 'version': version, 'images': images}
    Path(path).write_text(json.dumps(patch, indent=1) + '\n')


def join_patches(args):
    parts = [json.loads(Path(p).read_text()) for p in args.parts]
    save_patch(args.out, parts[0]['version'], {name: image for p in parts for name, image in p['images'].items()})


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--prefix', default='arm-none-eabi-')
    sub = ap.add_subparsers(dest='command', required=True)
    p = sub.add_parser('hooks')
    p.add_argument('layout')
    p.add_argument('out')
    p = sub.add_parser('script')
    p.add_argument('layout')
    p.add_argument('out')
    p.add_argument('objects', nargs='+')
    p.add_argument('--first', nargs=2, metavar=('MAP', 'LIST'), help='the map and the --print-gc-sections of a first link')
    p = sub.add_parser('patch')
    p.add_argument('layout')
    p.add_argument('elf')
    p.add_argument('out')
    p.add_argument('--version', default='dev')
    p = sub.add_parser('join')
    p.add_argument('out')
    p.add_argument('parts', nargs='+')
    p = sub.add_parser('stamp')
    p.add_argument('image')
    args = ap.parse_args()
    {'hooks': make_hooks, 'script': make_script, 'patch': make_patch, 'join': join_patches,
     'stamp': stamp_image}[args.command](args)


if __name__ == '__main__':
    main()
