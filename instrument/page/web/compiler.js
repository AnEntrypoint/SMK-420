// SPDX-License-Identifier: GPL-3.0-only AND MIT
// After web/jit.js of fm1-emu, Copyright (c) Joakim Eriksson, MIT
const clock = globalThis.performance?.now ? () => performance.now() : () => Date.now();

export function compiler(exports, stats) {
  let next;
  return {
    fm1_jit_compile(at, length, read, write, operation) {
      const began = clock();
      try {
        const x = exports();
        const table = x.__indirect_function_table;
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
        stats.compiling += clock() - began;
      }
    },
  };
}
