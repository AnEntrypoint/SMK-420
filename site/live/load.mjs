import { readFile } from 'node:fs/promises';
import { deflateSync, crc32 } from 'node:zlib';

export async function load(path) {
  const { instance } = await WebAssembly.instantiate(await readFile(path), {});
  const e = instance.exports, bytes = () => new Uint8Array(e.memory.buffer);
  const text = at => { const b = bytes(); let end = at; while (b[end]) end++; return new TextDecoder().decode(b.subarray(at, end)); };
  const run = ms => { for (let left = Math.ceil(ms * 44.1 / 32); left > 0; left -= 32) e.run(Math.min(left, 32)); };
  const settle = () => { e.see(); for (let i = 0; i < 60 && e.look(200); i++) e.see(); };
  const press = (button, down) => e.act(0, button, down);
  return {
    e, run, settle, press,
    facts: () => JSON.parse(text(e.tell())),
    tap(button) { press(button, 1); run(60); press(button, 0); run(30); },
    pad(p, velocity = 110) { e.act(1, p, velocity); run(80); e.act(1, p, 0); run(20); },
    key(k, velocity, ms) { e.act(2, k, velocity); run(ms); e.act(2, k, 0); },
    turn(knob, by) { e.act(3, knob, by); },
    play(events, times = {}) {
      let at = 0;
      for (const [t, what, which, value] of events) { if (t > at) { times.each ? times.each(t - at) : run(t - at); at = t; } e.act(what, which, value); }
    },
    sent() { const at = e.at_sent(); return Array.from(bytes().slice(at, at + e.sent_size())); },
    lights() { return Array.from(bytes().slice(e.at_lights(), e.at_lights() + 66)); },
    words() { return text(e.at_words()).split('\n').filter(Boolean); },
    shown() {
      const at = e.at_shown(), lines = [];
      for (let i = 0; i < 6; i++) lines.push(text(at + 32 * i));
      return lines;
    },
    panel() {
      const at = e.at_shown(), pairs = (from, n, size, wide) => [...Array(n).keys()].map(i => text(at + from + i * size).slice(0, wide));
      const names = pairs(192, 12, 26, 12), values = pairs(204, 12, 26, 12);
      return { dials: names.map((n, i) => [n, values[i]]), keys: pairs(504, 12, 12, 12), lines: this.shown(), values: Array.from(new Int32Array(e.memory.buffer, e.at_values(), 8)) };
    },
    png() {
      const at = e.at_dots(), dots = new Uint16Array(e.memory.buffer.slice(at, at + 240 * 240 * 2)), raw = Buffer.alloc(240 * 721);
      for (let y = 0; y < 240; y++) for (let x = 0; x < 240; x++) {
        const c = dots[y * 240 + x], to = y * 721 + 1 + x * 3;
        raw[to] = Math.round((c >> 11) * 255 / 31); raw[to + 1] = Math.round((c >> 5 & 63) * 255 / 63); raw[to + 2] = Math.round((c & 31) * 255 / 31);
      }
      const chunk = (kind, data) => { const body = Buffer.concat([Buffer.from(kind), data]), out = Buffer.alloc(8 + data.length + 4); out.writeUInt32BE(data.length); body.copy(out, 4); out.writeUInt32BE(crc32(body), 8 + data.length); return out; };
      const head = Buffer.alloc(13); head.writeUInt32BE(240, 0); head.writeUInt32BE(240, 4); head[8] = 8; head[9] = 2;
      return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', head), chunk('IDAT', deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0))]);
    },
    loudest(blocks = 32) {
      e.run(blocks);
      const at = e.at_sound() >> 2, f = new Float32Array(e.memory.buffer), stride = e.sound_stride();
      let most = 0;
      for (let i = 0; i < blocks * 32; i++) for (const c of [0, stride]) { const v = Math.abs(f[at + c + i]); if (!(v <= most)) most = v; }
      return most;
    },
  };
}
