# SPDX-License-Identifier: GPL-3.0-only
import os
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[3]
KEEP = 10
AIM = 362

PLACES = [
    ('    (clock[0].max(clock[1]), busy)\n', '    HANDLING.with(|h| h.set(handling));\n    (clock[0].max(clock[1]), busy)\n'),
    ('        clock[core] += took;\n', '        clock[core] += took;\n        handling += took;\n'),
    ('        clock[core] += long + 0.35;\n', '        clock[core] += long + 0.35;\n        handling += 0.35;\n'),
    ('    let mut over = [false; 2];\n', '    let mut over = [false, std::env::var_os("ONE_CORE").is_some()];\n    let mut handling = 0.0;\n'),
    ('fn block(c: &mut Chip', 'std::thread_local! { static HANDLING: std::cell::Cell<f64> = const { std::cell::Cell::new(0.0) }; }\n\nfn block(c: &mut Chip'),
    ('\n    if block % 120 == 0 { c.call("bench_notes", &[if later == 0 { drums } else { 0 }]); }\n', '\n    if block % 120 == 0 { c.call(if std::env::var_os("HELD").is_some() { "bench_drums" } else { "bench_notes" }, &[if later == 0 { drums } else { 0 }]); }\n'),
    ('    let done: Vec<_> = std::thread::scope(|s| {\n', '    let jobs: Vec<_> = jobs.into_iter().filter(|j| std::env::var_os("HELD").is_none() && std::env::var_os("ONE_CORE").is_none() || j.3 && !j.4).collect();\n    let done: Vec<_> = std::thread::scope(|s| {\n'),
    ('        for _ in 0..1000 { block(c, &mut each); c.call("bench_mix", &[]); }\n', '        for _ in 0..1379 { block(c, &mut each); c.call("bench_mix", &[]); }\n'),
    ('        let long = end + mix;\n', '        let long = end + mix;\n        println!("BLOCK {style} {busy} {drums} {} {} {number} {long:.2} {worked:.2} {mix:.2} {:.2} {}", settled as u32, changes as u32, HANDLING.with(|h| h.get()), each.iter().map(|x| format!("{x:.2}")).collect::<Vec<_>>().join(","));\n'),
]


def run(command, **more):
    return subprocess.run(command, check=True, text=True, **more)


def build(work, commit, tools):
    tree = work / commit[:12]
    run(f'rm -rf {tree}; mkdir -p {tree}; git -C {ROOT} cat-file -e {commit}^{{commit}} 2>/dev/null || git -C {ROOT} fetch -q --depth 1 origin {commit}; git -C {ROOT} archive {commit} instrument/sound | tar -x -C {tree}', shell=True)
    chip = tree / 'instrument/sound/chip'
    main = chip / 'src/main.rs'
    text = main.read_text()
    for old, new in PLACES:
        assert text.count(old) == 1, (old, text.count(old))
        text = text.replace(old, new)
    main.write_text(text)
    flags = '-target pi32v2 -mcpu=r3 -mfprev1 -ffp-contract=off -O2 -fno-builtin -Wno-unused-function'
    run(f'{tools}/pi32v2/bin/clang {flags} -c {chip}/bench.c -o {tree}/bench.o && {tools}/pi32v2/bin/ld -T {chip}/link.ld {tree}/bench.o -o {tree}/bench.elf && {tools}/common/bin/objcopy -O binary -j .text {tree}/bench.elf {tree}/bench.bin && {tools}/common/bin/objdump -t {tree}/bench.elf > {tree}/bench.sym && {tools}/common/bin/objdump -d -mcpu=r3 -mattr=+fprev1 {tree}/bench.elf > {tree}/bench.dis', shell=True)
    run(f'cargo build -j {os.environ.get("JOBS", 1)} --release -q --manifest-path {chip}/Cargo.toml', shell=True, env={**os.environ, 'CARGO_TARGET_DIR': str(work / 'target')})
    run(f'cp {work}/target/release/chip {tree}/share', shell=True)
    return tree


def jobs_of(tree):
    text = '#include "jobs.h"\nint printf(const char *, ...);\nint main(void) { printf("%d %d %d %d %d %d %d %d %d %d %d %d", SND_JOB_DRUMS_OPEN, SND_JOB_PARTS_OPEN, SND_JOB_DRUMS_CLOSE, SND_JOB_STAB_CLOSE, SND_JOB_PAD_CLOSE, SND_JOB_DRUMS_PIECE, SND_DRUM_PIECES, SND_JOB_STAB_PIECE, SND_STAB_PIECES, SND_JOB_PAD_PIECE, SND_PAD_PIECES, SND_JOBS); }'
    run(['gcc', '-std=gnu11', '-w', '-I', tree / 'instrument/sound', '-x', 'c', '-', '-o', tree / 'jobs', '-lm'], input=text)
    return [int(x) for x in subprocess.run([tree / 'jobs'], capture_output=True, text=True, check=True).stdout.split()]


def chain(each, at):
    drums_open, parts_open, drums_close, stab_close, pad_close, drum, drums, stab, stabs, pad, pads, _ = at
    ways = [each[drums_open] + max(each[drum:drum + drums]) + each[drums_close], each[parts_open] + max(each[stab:stab + stabs]) + each[stab_close], each[parts_open] + max(each[pad:pad + pads]) + each[pad_close]]
    return max(ways + list(each))


def said(tree, at, way=''):
    env = {**os.environ, **({way: '1'} if way else {})}
    out = subprocess.run([tree / 'share', tree / 'bench.bin', tree / 'bench.sym', tree / 'bench.dis', tree / 'profile.txt'], capture_output=True, text=True, check=True, env=env).stdout
    sets = {}
    for line in out.splitlines():
        if line.startswith('BLOCK '):
            style, busy, drums, settled, changes, number, long, worked, mix, handling, each = line.split()[1:]
            each = [float(x) for x in each.split(',')]
            assert len(each) == at[-1]
            sets.setdefault((int(busy), int(drums), int(settled), int(changes)), []).append((float(long), float(worked), float(mix), float(handling), chain(each, at), int(style), int(number), each))
    return sets, [x for x in out.splitlines() if x.startswith('chip worst')]


def main(work, tools, *commits):
    work = pathlib.Path(work)
    wrong = 0
    for commit in commits:
        tree = build(work, commit, tools)
        at = jobs_of(tree)
        sets, worst = said(tree, at)
        print(f'\n{commit[:7]}: {" ".join(worst)}')
        for (busy, drums, settled, changes), blocks in sorted(sets.items()):
            what = f'busy {busy}, {drums} drums' + (', kit and sounds change' if changes else '' if settled else ', just chosen')
            mean = [sum(b[i] for b in blocks) / len(blocks) for i in range(5)]
            over = sum(b[0] > AIM for b in blocks)
            both = sum(max(b[1] / 2, b[4]) + b[2] > AIM for b in blocks)
            print(f'{what}: {len(blocks)} blocks, on average {mean[0]:.0f} us long, {mean[1]:.0f} of pieces and {mean[2]:.0f} of mixing; over {AIM} us: {over}, with perfect sharing of the pieces still {both}')
            for long, worked, mix, handling, longest, style, number, each in sorted(blocks, key=lambda b: -b[0])[:KEEP]:
                ends = long - mix
                waits = 2 * ends - worked - handling
                print(f'  {long:4.0f} us: pieces {worked:4.0f} + mixing {mix:3.0f}; half of the pieces {worked / 2:4.0f}, + mixing {worked / 2 + mix:4.0f}, half of everything {(worked + mix) / 2:4.0f}; both cores take {handling:3.0f}, wait {waits:3.0f}, and one while the other mixes {mix:3.0f}; longest chain {longest:4.0f}; style {style} block {number}')
            long, worked, mix, handling, longest, style, number, each = max(blocks)
            print('    pieces of the longest: ' + ' '.join(f'{x:.0f}' for x in each))
        held, _ = said(tree, at, 'HELD')
        print('chords held for a second before the drums come, against chords struck with them')
        for key, blocks in sorted(held.items()):
            a, b = max(blocks), max(sets[key])
            rise = sum(x[0] for x in blocks) / len(blocks) - sum(x[0] for x in sets[key]) / len(sets[key])
            print(f'  busy {key[0]}, {key[1]} drums: longest {a[0]:.0f} us (pieces {a[1]:.0f}, style {a[5]} block {a[6]}) against {b[0]:.0f} (pieces {b[1]:.0f}); on average {rise:+.0f} us; over {AIM} us {sum(x[0] > AIM for x in blocks)} against {sum(x[0] > AIM for x in sets[key])} of {len(blocks)}')
            for style in range(6):
                one, two = [max(x[0] for x in y if x[5] == style) if any(x[5] == style for x in y) else 0 for y in (blocks, sets[key])]
                print(f'    style {style}: {one:.0f} against {two:.0f}')
        alone, _ = said(tree, at, 'ONE_CORE')
        for key in ((1, 4, 1, 0), (2, 12, 1, 0)):
            a, b = max(alone[key]), max(sets[key])
            right = abs(a[0] - a[1] - a[2] - a[3]) < 3 and a[0] > 1.4 * b[0]
            wrong += not right
            print(f'{"ok  " if right else "FAIL"} the same on one core, busy {key[0]}, {key[1]} drums: longest {a[0]:.0f} us = pieces {a[1]:.0f} + mixing {a[2]:.0f} + taking {a[3]:.0f}, against {b[0]:.0f} on two')
    return int(wrong > 0)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
