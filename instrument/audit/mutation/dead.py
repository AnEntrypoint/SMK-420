import pathlib, subprocess, sys

root = pathlib.Path(__file__).resolve().parents[2]
path = root / 'emu/src/bin/cases.rs'
text = path.read_text()


def put(old, new, times=1):
    global text
    assert text.count(old) == times, (text.count(old), old)
    text = text.replace(old, new)


put('self.k.act(', 'self.act(', text.count('self.k.act('))
put('self.k.send(', 'self.send(', text.count('self.k.send('))
put('    problems: Vec<String>,\n}', '    problems: Vec<String>,\n    skew: u64,\n    frozen: bool,\n}')
put('lights: vec![], problems: vec![] }', 'lights: vec![], problems: vec![], skew: 0, frozen: false }')
put('fn now(&self) -> u64 { self.k.microseconds() / 1000 }', '''fn now(&self) -> u64 { (self.k.microseconds() + self.skew) / 1000 }
    fn dead(&self, how: &str) -> bool { self.k.label != "learn" && std::env::var("DEAD").map_or(false, |d| d == how) }
    fn act(&mut self, a: Action) { if !self.dead("deaf") { self.k.act(a); } }
    fn send(&mut self, b: &[u8]) { if !self.dead("deaf") { self.k.send(b); } }''')
put('            self.k.wait(1);\n', '            if self.frozen { self.skew += 1000; } else { self.k.wait(1); }\n')
put('        let mut writes = 0;\n        let mut at = 0;\n', '        self.frozen = self.dead("frozen");\n        let mut writes = 0;\n        let mut at = 0;\n')
put('        let heard = Sound::stereo(&self.k.m.soc.periph.audio[from & !1..]);\n',
    '        let heard = if self.dead("mute") || self.dead("frozen") { Sound(vec![0.0; (ms as f32 * RATE / 1000.0) as usize]) } else { Sound::stereo(&self.k.m.soc.periph.audio[from & !1..]) };\n')
path.write_text(text)
