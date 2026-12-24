import pathlib, shutil, subprocess, sys, tempfile

MISS = '(s - at).abs() > off'
WHOLE = 'if !self.running || (count as f32 * gap - self.length_ms).abs() > ROUND_IS_WHOLE_MS {'
KEPT = '.filter(|at| (-reach..self.length_ms + reach).contains(at)).collect()'
RANGE = '.filter(|at| (self.from_ms..self.to_ms).contains(at)).filter(|at| {'
BEFORE = 'if known(before) && calm_before { -LOOKED_AROUND_MS } else { 0.0 }'
AFTER = 'if known(after) { LOOKED_AROUND_MS } else { 0.0 }'
BOTH = 'if self.running { let all: Vec<f32> = strikes.iter().cloned().filter(|at| (self.from_ms..self.to_ms).contains(at)).collect(); return if RIGHT { Ok(()) } else { Err(String::new()) }; }\n        ' + WHOLE
CALM = 'let calm_before = self.now() >= self.calm_since + CALM_MS;'
AROUND = 'Around::new(before, heard, &after, during.is_empty(), calm_before)'
ASKS = 'word(1) == "onsets" || word(1) == "repeats"'
HEAR = {
    'both edges counted': [(WHOLE, BOTH.replace('RIGHT', 'all.len() == count'))],
    'both edges counted, one more allowed': [(WHOLE, BOTH.replace('RIGHT', 'every(&all, count, gap)'))],
    'the next round stands in for a missing strike': [(MISS, '{ let d = (s - at).rem_euclid(self.length_ms); d.min(self.length_ms - d) > off }')],
    'the next round stands in at the edges only': [(MISS, '{ let near = *at < 100.0 || *at > self.length_ms - 100.0; let d = (s - at).rem_euclid(self.length_ms); (if near { d.min(self.length_ms - d) } else { (s - at).abs() }) > off }')],
    'a strike missing at the start is not asked for': [('let begin = ((self.from_ms - first) / gap).ceil() as i32;', 'let begin = ((self.from_ms + 120.0 - first) / gap).ceil() as i32;')],
    'a real double becomes one': [(KEPT, '.filter(|at| (-reach..self.length_ms + reach).contains(at)).fold(vec![], |mut kept: Vec<f32>, at| { if kept.last().map_or(true, |last| at - last > 100.0) { kept.push(at); } kept })')],
    'a real double is dropped at the edges only': [(RANGE, RANGE.replace('.filter(|at| {', '.filter(|at| *at > 120.0 && *at < self.length_ms - 120.0).filter(|at| {'))],
    'extra is never told': [('if extra.is_empty() && missing.is_empty()', 'if missing.is_empty()')],
    'missing is never told': [('if extra.is_empty() && missing.is_empty()', 'if extra.is_empty()')],
    'calm_before always true': [('known(before) && calm_before', 'known(before)')],
    'calm_before always false': [('known(before) && calm_before', 'known(before) && false')],
    'from_ms 100 earlier': [(BEFORE, BEFORE.replace('-LOOKED_AROUND_MS }', '-LOOKED_AROUND_MS - 100.0 }'))],
    'from_ms 100 later': [(BEFORE, BEFORE.replace('-LOOKED_AROUND_MS }', '0.0 }'))],
    'to_ms 100 earlier': [(AFTER, AFTER.replace('{ LOOKED_AROUND_MS }', '{ 0.0 }'))],
    'to_ms 100 later': [(AFTER, AFTER.replace('{ LOOKED_AROUND_MS }', '{ LOOKED_AROUND_MS + 100.0 }'))],
}
CASES = {
    'player: calm_before always true': [(CALM, 'let calm_before = true;')],
    'player: calm_before always false': [(CALM, 'let calm_before = false;')],
    'player: a recording with presses counts as running': [(AROUND, 'Around::new(before, heard, &after, true, calm_before)')],
    'player: onsets are not asked of the strikes': [(ASKS, 'word(1) == "repeats"')],
    'player: a place may lie anywhere': [('a.length(), 14.0)', 'a.length(), 1400.0)')],
}
PROBES = '''
    #[test]
    fn shown_places_let_extra_strikes_pass() {
        let a = cut(&kicks_at((0..24).map(|i| 250.0 * i as f32)), 2100.0, 2000.0);
        assert!(at_four_places(&a).is_err(), "places 0 500 1000 1500 are right with strikes at {:.0?}", a.strikes_like(&kick()));
    }
    #[test]
    fn steady_tells_the_same_extra_strikes() {
        let a = cut(&kicks_at((0..24).map(|i| 250.0 * i as f32)), 2100.0, 2000.0);
        assert!(four(&a).is_err());
    }
'''


def change(file, swaps):
    code, *tests = file.read_text().split('#[cfg(test)]', 1)
    for old, new in swaps:
        assert code.count(old) == 1, (code.count(old), old)
        code = code.replace(old, new)
    file.write_text('#[cfg(test)]'.join([code, *tests]))


def reds(crate, swaps, probes=''):
    with tempfile.TemporaryDirectory() as place:
        copy = pathlib.Path(place)
        for part in ('src', 'tests'):
            shutil.copytree(crate / part, copy / part)
        file = copy / 'src/hear.rs'
        change(file, swaps)
        if probes:
            text = file.read_text().rstrip()
            assert text.endswith('}')
            file.write_text(text[:-1] + probes + '}\n')
        built = subprocess.run(['rustc', '--edition', '2021', '-O', '-A', 'warnings', '--test', '-o', str(copy / 'hear'), str(copy / 'tests/hear_limits.rs')], capture_output=True, text=True)
        assert built.returncode == 0, built.stderr[-2000:]
        ran = subprocess.run([str(copy / 'hear'), '--test-threads=1'], capture_output=True, text=True)
        assert 'test result' in ran.stdout, ran.stderr[-2000:]
        return sorted(l.split()[1].split('::')[-1] for l in ran.stdout.splitlines() if l.startswith('test ') and l.endswith('FAILED')), ran.stdout


def main():
    how, crate = sys.argv[1], pathlib.Path(sys.argv[2])
    if how == 'names':
        print('\n'.join(CASES | HEAR))
    elif how == 'apply':
        name = sys.argv[3]
        change(crate / 'src' / ('cases.rs' if name in CASES else 'hear.rs'), (CASES | HEAR)[name])
    else:
        missed = 0
        for name, swaps in {'unchanged': [], **HEAR}.items():
            red, _ = reds(crate, swaps)
            right = bool(red) == bool(swaps)
            missed += not right
            print('right' if right else 'WRONG', name, '|', ', '.join(red) or 'all tests green', flush=True)
        red, said = reds(crate, [], PROBES)
        print('probes red:', red)
        print('\n'.join(l for l in said.splitlines() if 'are right with strikes' in l))
        sys.exit(missed > 0)


main()
