class Instrument extends AudioWorkletProcessor {
  constructor({ processorOptions }) {
    super();
    this.e = new WebAssembly.Instance(new WebAssembly.Module(processorOptions.code), {}).exports;
    this.e.start();
    this.queue = [];
    this.at = 0;
    this.blocks = 0;
    this.drawn = 0;
    this.on = true;
    this.port.onmessage = ({ data }) => this.told(data);
  }
  told(data) {
    if (data.act) this.e.act(...data.act);
    if (data.sound) this.e.sound_choose(...data.sound);
    if (data.kit !== undefined) this.e.kit_choose(...data.kit);
    if (data.off) this.on = false;
    if (data.fresh) { this.queue = []; this.e.start(); this.e.run(32); }
    if (data.before) this.skip(data.before);
    if (data.events) { this.queue = data.events.slice(); this.at = 0; this.script = data.script; }
    if (data.stop) { this.queue = []; this.script = null; }
  }
  skip(events) {
    let at = 0;
    for (const [t, what, which, value] of events) {
      for (let left = Math.round((t - at) * 1.378); left > 0; left -= 32) this.e.run(Math.min(32, left));
      at = Math.max(at, t);
      this.e.act(what, which, value);
    }
    this.e.run(32);
  }
  words(at, size) {
    let text = '';
    for (let i = at; i < at + size && this.bytes[i]; i++) text += String.fromCharCode(this.bytes[i]);
    return text;
  }
  shows() {
    const e = this.e, size = 240 * 240 * 2, from = e.at_dots(), dots = this.drawn ? e.memory.buffer.slice(from, from + size) : null, shown = e.at_shown(), lights = e.at_lights(), dials = [], keys = [];
    this.bytes = new Uint8Array(e.memory.buffer);
    for (let i = 0; i < 12; i++) dials.push([this.words(shown + 192 + i * 26, 12), this.words(shown + 204 + i * 26, 12)]);
    for (let i = 0; i < 12; i++) keys.push(this.words(shown + 504 + i * 12, 12));
    const lines = [];
    for (let i = 0; i < 6; i++) lines.push(this.words(shown + i * 32, 32));
    this.drawn = 0;
    this.port.postMessage({ dots, lights: Array.from(this.bytes.subarray(lights, lights + 66)), dials, keys, lines, loops: [...Array(16).keys()].map(p => e.loop_state(p)), values: Array.from(new Int32Array(e.memory.buffer, e.at_values(), 8)) }, dots ? [dots] : []);
  }
  process(_, [out]) {
    const e = this.e, frames = out[0].length, blocks = frames / 32;
    if (this.queue.length || this.script) {
      while (this.queue.length && this.queue[0][0] <= this.at) {
        const [, what, which, value] = this.queue.shift();
        e.act(what, which, value);
        this.port.postMessage({ did: [what, which, value] });
      }
      this.at += frames / 44.1;
      if (!this.queue.length && this.script) { this.port.postMessage({ ended: this.script }); this.script = null; }
    }
    e.run(blocks);
    const at = e.at_sound() / 4, from = new Float32Array(e.memory.buffer), stride = e.sound_stride();
    out[0].set(from.subarray(at, at + frames));
    if (out[1]) out[1].set(from.subarray(at + stride, at + stride + frames));
    this.drawn += e.look(3);
    if (++this.blocks % 14 === 0) this.shows();
    return this.on;
  }
}
registerProcessor('smk37', Instrument);
