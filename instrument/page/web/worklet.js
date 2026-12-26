// SPDX-License-Identifier: GPL-3.0-only AND MIT
// The run budgets and the pace follow web/worklet.js of fm1-emu, Copyright (c) Joakim Eriksson, MIT
import { compiler } from "./compiler.js";
import { FADER_PLACES, FADER, PADS, SHORTEST_PAD_TOUCH, shortestPress } from "./feel.js";

const SECTOR = 4096;
const SCREEN = 240 * 240;
const BLOCKS_AHEAD = 1024;
const COMPILED_PER_BLOCK = 16;
const QUIET_BEFORE_KEEPING = 400;
const now = globalThis.performance?.now ? () => performance.now() : () => Date.now();

class Instrument extends AudioWorkletProcessor {
  constructor() {
    super();
    this.port.onmessage = ({ data }) => this.hear(data);
  }

  async hear(message) {
    if (message.type === "power") {
      try {
        await this.power(message);
      } catch (error) {
        this.port.postMessage({ type: "failed", why: String(error) });
      }
    } else if (this.x) this[message.type]?.(message);
  }

  async power({ wasm, firmware, sectors, mhz }) {
    this.x = null;
    if (wasm) this.module = await WebAssembly.compile(wasm);
    let x;
    this.code = { compiled: 0, refused: 0, compiling: 0 };
    ({ exports: x } = await WebAssembly.instantiate(this.module, { env: compiler(() => x, this.code) }));
    const lend = (bytes) => {
      const at = x.fm1_alloc(bytes.length);
      new Uint8Array(x.memory.buffer, at, bytes.length).set(bytes);
      return [at, bytes.length];
    };
    x.fm1_jit(1, COMPILED_PER_BLOCK);
    x.fm1_flash_part(1);
    x.fm1_ahead(BLOCKS_AHEAD);
    if (x.fm1_boot_fwsc(...lend(firmware), 0, 0, mhz)) throw new Error("the firmware does not start");
    if (sectors.length && x.fm1_flash_restore(...lend(sectors))) throw new Error("the stored sectors do not load");
    FADER_PLACES.forEach((place, i) => x.fm1_analog(FADER + i, place));
    this.mhz = mhz;
    this.budget = mhz * 1e6 * 0.02;
    this.pressed = new Map();
    this.leaving = [];
    this.sounding = false;
    this.lost = 0;
    this.revision = this.kept = x.fm1_flash_revision();
    this.changed = 0;
    this.seen = undefined;
    this.count = { frames: 0, busy: 0, worst: 0 };
    this.x = x;
    this.port.postMessage({ type: "powered" });
  }

  key({ id, down, gap = 8000 }) {
    this.press(`key${id}`, down, shortestPress(id, gap), () => {
      this.x.fm1_velocity(gap);
      this.x.fm1_key(id, 1);
    }, () => this.x.fm1_key(id, 0));
  }

  pad({ id, force }) {
    if (force && this.pressed.has(`pad${id}`)) this.x.fm1_analog(id, force);
    else this.press(`pad${id}`, force > 0, SHORTEST_PAD_TOUCH, () => this.x.fm1_analog(id, force), () => this.x.fm1_analog(id, 0));
  }

  press(what, down, shortest, begin, end) {
    this.leaving = this.leaving.filter((leave) => {
      if (leave.what !== what || !down) return true;
      leave.end();
      return false;
    });
    if (down) {
      this.pressed.set(what, this.x.fm1_ms() + shortest);
      begin();
    } else if (this.pressed.has(what)) this.leaving.push({ what, at: this.pressed.get(what), end });
  }

  turn({ knob, clicks }) {
    this.x.fm1_enc(knob, clicks);
  }

  slide({ index, value }) {
    this.x.fm1_analog(index, value);
  }

  lift() {
    const time = this.x.fm1_ms();
    this.leaving = this.leaving.filter(({ what, at, end }) => {
      if (time < at) return true;
      end();
      this.pressed.delete(what);
      return false;
    });
  }

  process(_, [out]) {
    const { x } = this;
    if (!x) return true;
    const began = now();
    const frames = out[0].length;
    if (this.leaving.length) this.lift();
    let real;
    try {
      real = x.fm1_render(frames, this.budget);
    } catch (error) {
      this.x = null;
      this.port.postMessage({ type: "failed", why: String(error) });
      return true;
    }
    const memory = x.memory.buffer;
    out[0].set(new Float32Array(memory, x.fm1_out_l(), frames));
    out[1]?.set(new Float32Array(memory, x.fm1_out_r(), frames));
    if (real && !this.sounding) {
      this.sounding = true;
      this.budget = (this.mhz * 1e6 * 1.5 * frames) / sampleRate;
    }
    if (this.sounding && real < frames) this.lost++;
    this.count.frames += frames;
    const tell = this.count.frames >= sampleRate / 30;
    if (tell) this.show(x);
    const took = now() - began;
    this.count.busy += took;
    this.count.worst = Math.max(this.count.worst, took);
    if (tell) {
      this.told = this.count;
      this.count = { frames: 0, busy: 0, worst: 0 };
    }
    return true;
  }

  show(x) {
    const memory = x.memory.buffer;
    const drawn = x.fm1_lcd_revision();
    const screen = drawn === this.seen ? null : new Uint16Array(memory, x.fm1_lcd(), SCREEN).slice();
    this.seen = drawn;
    const lamps = new Float32Array(memory, x.fm1_leds(), 19).slice();
    const pads = new Uint32Array(memory, x.fm1_pads(), PADS).slice();
    this.port.postMessage(
      { type: "look", screen, lamps, pads, ms: x.fm1_ms(), lost: this.lost, unfilled: x.fm1_starved(), stopped: x.fm1_halted() === 1, sounding: this.sounding, work: this.told, writes: this.revision, code: this.code },
      [lamps.buffer, pads.buffer, ...(screen ? [screen.buffer] : [])],
    );
    this.keep(x);
  }

  keep(x) {
    const revision = x.fm1_flash_revision();
    if (revision !== this.revision) {
      this.revision = revision;
      this.changed = x.fm1_ms();
    }
    if (this.revision === this.kept || x.fm1_flash_busy() || x.fm1_ms() - this.changed < QUIET_BEFORE_KEEPING) return;
    this.kept = this.revision;
    const length = x.fm1_flash_len();
    const flash = new Uint32Array(x.memory.buffer, x.fm1_flash(), length / 4);
    const fresh = new Uint32Array(x.memory.buffer, x.fm1_flash_base(), length / 4);
    const sectors = [];
    for (let at = 0; at < length; at += SECTOR) {
      const from = at / 4;
      const to = from + SECTOR / 4;
      let i = from;
      while (i < to && flash[i] === fresh[i]) i++;
      if (i < to) sectors.push(new Uint32Array([at]), flash.slice(from, to));
    }
    const kept = new Uint32Array(sectors.reduce((sum, part) => sum + part.length, 0));
    let at = 0;
    for (const part of sectors) {
      kept.set(part, at);
      at += part.length;
    }
    this.port.postMessage({ type: "stored", sectors: new Uint8Array(kept.buffer) }, [kept.buffer]);
  }
}

registerProcessor("instrument", Instrument);
