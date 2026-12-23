// SPDX-License-Identifier: GPL-3.0-only
import { cpus } from "node:os";
import { machine } from "./machine.mjs";

const [wasm, firmware, sectors, pictures] = process.argv.slice(2);
const QUANTUM = 128 / 44.1;
const steps = [];
let clock = 5000;
const at = (what, wait = 100) => {
  steps.push(`${clock}:${what}`);
  clock += wait;
};
const tap = (button, wait = 300) => {
  at(button);
  at(button + "^", wait);
};
const track = (number) => {
  at("seq", 700);
  at(`a${number}:800`, 120);
  at(`a${number}:0`, 200);
  at("seq^", 400);
};
const notes = (keys, length, rest) => {
  for (const key of keys) at(`k${key}@100`, 5);
  clock += length;
  for (const key of keys) at(`k${key}^`, 5);
  clock += rest;
};
const looks = [];
const look = (name) => looks.push([clock, name]);

look("start");
track(0);
look("one");
tap("seqrec");
notes([12, 16, 19, 23], 1700, 200);
notes([12, 16, 19, 23], 1700, 200);
tap("seqrec");
look("one-loop");
track(1);
tap("seqrec", 1200);
for (let i = 0; i < 16; i++) notes([5 + (i % 3) * 2], 150, 80);
tap("seqrec");
look("two-loops");
track(2);
tap("seqrec", 1200);
for (let i = 0; i < 12; i++) notes([24 + (i % 4) * 2], 200, 120);
tap("seqrec");
look("three-loops");
track(3);
tap("seqrec", 1200);
for (let i = 0; i < 16; i++) notes(i % 2 ? [11, 9] : [5, 11], 60, 170);
tap("seqrec");
track(0);
look("four-loops");
const from = clock;
const to = from + 12000;
for (const key of [14, 17, 21, 24]) at(`k${key}@100`, 5);

const share = (sorted, part) => sorted[Math.max(0, Math.ceil(sorted.length * part) - 1)];

async function measure(name, options, seen) {
  const m = await machine({ wasm, firmware, sectors, script: steps.join(","), ...options });
  if (seen) {
    for (const [when, what] of looks) {
      m.until(when);
      m.picture(`${pictures}/${what}.png`);
      console.log(`${what} at ${when} ms: pads ${m.pads().join(" ")}`);
    }
  }
  m.until(from);
  const [startMs, idle, starved, began] = [m.x.fm1_ms(), m.x.fm1_idle_ms(), m.x.fm1_starved(), performance.now()];
  const took = [];
  let loudest = 0, short = 0, energy = 0, samples = 0;
  m.until(to, (ms, real, left) => {
    took.push(ms);
    short += real < 128;
    for (const v of left()) {
      loudest = Math.max(loudest, Math.abs(v));
      energy += v * v;
      samples++;
    }
  });
  const wall = performance.now() - began;
  const ran = m.x.fm1_ms() - startMs;
  took.sort((a, b) => a - b);
  const result = {
    name,
    speed: +(ran / wall).toFixed(2),
    idle: +((m.x.fm1_idle_ms() - idle) / ran).toFixed(2),
    block: { half: +share(took, 0.5).toFixed(2), most: +share(took, 0.99).toFixed(2), worst: +share(took, 1).toFixed(2), late: took.filter((t) => t > QUANTUM).length, of: took.length },
    unfilled: m.x.fm1_starved() - starved,
    short,
    loudest: +loudest.toFixed(3),
    level: +Math.sqrt(energy / samples).toFixed(4),
    code: m.stats,
    secondCoreStopped: m.x.fm1_cpu1_fault(),
  };
  console.log(JSON.stringify(result));
  if (seen) m.picture(`${pictures}/end.png`);
}

console.log(`${cpus()[0].model}, node ${process.version}, V8 ${process.versions.v8}`);
await measure("240 MHz", {}, true);
await measure("200 MHz", { mhz: 200 });
await measure("160 MHz", { mhz: 160 });
await measure("120 MHz", { mhz: 120 });
await measure("240 MHz again", {});
