import pathlib
import sys

emulator = pathlib.Path(sys.argv[1]) / "crates"
here = pathlib.Path(__file__).parent


def change(name, pairs):
    path = emulator / name
    text = path.read_text()
    for old, new in pairs:
        if text.count(old) != 1:
            sys.exit(f"{name}: {text.count(old)} places for {old[:80]!r}")
        text = text.replace(old, new)
    path.write_text(text)


(emulator / "fm1-core/src/watch.rs").write_text((here / "watch.rs").read_text())
change("fm1-core/src/lib.rs", [
    ("pub mod timing;\n", "pub mod timing;\npub mod watch;\n"),
    ("        if trace_on() {\n            return Ok((0, false));", "        if trace_on() || watch::on() {\n            return Ok((0, false));"),
    ("    fn step_one<B: Bus>(&mut self, bus: &mut B) -> Result<(), CoreError> {\n",
     "    fn step_one<B: Bus>(&mut self, bus: &mut B) -> Result<(), CoreError> {\n        if watch::on() { watch::at(self.core_id, self.pc, self.sp, self.rets); }\n"),
    ("    pub fn interrupt(&mut self, handler: u32, prio: u8) {\n",
     "    pub fn interrupt(&mut self, handler: u32, prio: u8) {\n        if watch::on() { watch::interrupt(self.core_id, self.pc, self.sp); }\n"),
])
soc = (emulator / "fm1-soc/src/lib.rs").read_text()
head, bus = soc.split("impl Bus for Soc {", 1)
bus, tail = bus.split("\nimpl Soc {", 1)
hook = "        if fm1_core::watch::on() { fm1_core::watch::%s; }\n"
for name, call in [("read8(&mut self, addr: u32) -> u8", "read(addr, 1)"), ("read16(&mut self, addr: u32) -> u16", "read(addr, 2)"),
                   ("read32(&mut self, addr: u32) -> u32", "read(addr, 4)"), ("write8(&mut self, addr: u32, value: u8)", "write(addr, 1, value as u32)"),
                   ("write16(&mut self, addr: u32, value: u16)", "write(addr, 2, value as u32)"), ("write32(&mut self, addr: u32, value: u32)", "write(addr, 4, value)")]:
    line = f"    fn {name} {{\n"
    if bus.count(line) != 1:
        sys.exit(f"bus: {bus.count(line)} places for {name}")
    bus = bus.replace(line, line + hook % call)
inner = "let v = self.read32(addr & !3);"
if bus.count(inner) != 1:
    sys.exit("bus: the halfword load has changed")
bus = bus.replace(inner, "let v = fm1_core::watch::quiet(|| self.read32(addr & !3));")
due = "let due = self.periph.advance(n);"
tail = tail
soc = head + "impl Bus for Soc {" + bus + "\nimpl Soc {" + tail
if soc.count(due) != 1:
    sys.exit("soc: the clock has changed")
soc = soc.replace(due, "let _device = fm1_core::watch::Device::new();\n        " + due)
(emulator / "fm1-soc/src/lib.rs").write_text(soc)
print("hooked")
