// SPDX-License-Identifier: GPL-3.0-only
import { readFileSync, writeFileSync } from "node:fs";
import { deflateSync, crc32 } from "node:zlib";

const RATE = 44100;
const FRAMES = 128;

const compiler = (exports, stats) => {
  let next;
  return {
    fm1_jit_compile(at, length, read, write, operation) {
      const x = exports();
      const table = x.__indirect_function_table;
      const began = performance.now();
      try {
        const code = new Uint8Array(x.memory.buffer, at, length).slice();
        const env = { memory: x.memory, h_read: table.get(read), h_write: table.get(write), h_op: table.get(operation) };
        const { run } = new WebAssembly.Instance(new WebAssembly.Module(code), { env }).exports;
        if (next === undefined || next >= table.length) next = table.grow(256);
        table.set(next, run);
        stats.compiled++;
        return next++;
      } catch {
        stats.refused++;
        return 0;
      } finally {
        stats.compiling += performance.now() - began;
      }
    },
  };
};

export async function machine({ wasm, firmware, sectors, script = "", mhz = 240, compiled = true, ahead = 1024 }) {
  let x;
  const stats = { compiled: 0, refused: 0, compiling: 0 };
  const { instance } = await WebAssembly.instantiate(readFileSync(wasm), { env: compiler(() => x, stats) });
  x = instance.exports;
  const lend = (bytes) => {
    const at = x.fm1_alloc(bytes.length);
    new Uint8Array(x.memory.buffer, at, bytes.length).set(bytes);
    return [at, bytes.length];
  };
  x.fm1_jit(compiled ? 1 : 0, 16);
  x.fm1_flash_part(1);
  x.fm1_ahead(ahead);
  if (x.fm1_boot_fwsc(...lend(readFileSync(firmware)), 0, 0, mhz)) throw new Error("the package does not start");
  if (sectors && x.fm1_flash_restore(...lend(readFileSync(sectors)))) throw new Error("the prepared sectors do not load");
  if (script && x.fm1_bench_script(...lend(new TextEncoder().encode(script)))) throw new Error("the script does not load");
  const boot = Math.ceil(mhz * 1e6 * 0.02);
  const play = Math.ceil((mhz * 1e6 * 1.5 * FRAMES) / RATE);
  let budget = boot;
  return {
    x,
    stats,
    until(ms, each = () => {}) {
      while (x.fm1_ms() < ms) {
        const began = performance.now();
        const real = x.fm1_render(FRAMES, budget);
        const took = performance.now() - began;
        if (real) budget = play;
        if (x.fm1_halted()) throw new Error(`stopped at ${x.fm1_ms()} ms`);
        each(took, real, () => new Float32Array(x.memory.buffer, x.fm1_out_l(), FRAMES));
      }
    },
    picture(path) {
      writeFileSync(path, png(new Uint16Array(x.memory.buffer, x.fm1_lcd(), 240 * 240), 240, 240));
    },
    pads: () => [...new Uint32Array(x.memory.buffer, x.fm1_pads(), 16)].map((c) => c.toString(16).padStart(6, "0")),
  };
}

function png(pixels, width, height) {
  const rows = Buffer.alloc(height * (1 + width * 3));
  pixels.forEach((p, i) => {
    const at = Math.floor(i / width) * (1 + width * 3) + 1 + (i % width) * 3;
    rows[at] = ((p >> 11) * 255) / 31;
    rows[at + 1] = (((p >> 5) & 63) * 255) / 63;
    rows[at + 2] = ((p & 31) * 255) / 31;
  });
  const chunk = (name, data) => {
    const body = Buffer.concat([Buffer.from(name), data]);
    const out = Buffer.alloc(body.length + 8);
    out.writeUInt32BE(data.length);
    body.copy(out, 4);
    out.writeUInt32BE(crc32(body), body.length + 4);
    return out;
  };
  const head = Buffer.alloc(13);
  head.writeUInt32BE(width);
  head.writeUInt32BE(height, 4);
  head.set([8, 2, 0, 0, 0], 8);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", head), chunk("IDAT", deflateSync(rows)), chunk("IEND", Buffer.alloc(0))]);
}
