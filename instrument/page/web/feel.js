// SPDX-License-Identifier: GPL-3.0-only
export const KEYS = 37;
export const BUTTONS = 18;
export const PADS = 16;
export const FADER = 16;
export const PITCH = 20;
export const MOD = 21;
export const PEDAL = 22;
export const PITCH_REST = 535;
export const MOD_REST = 629;
export const PEDAL_UP = 985;
export const FADER_PLACES = [767, 767, 767, 512];

const STRENGTHS = [1, 32, 64, 96, 127];
const KEY_CURVE = [5, 640, 800, 920, 980];
const PAD_CURVE = [150, 650, 820, 950, 1020];

const between = (value, from, to) => {
  const v = Math.min(from[from.length - 1], Math.max(from[0], value));
  const i = Math.max(1, from.findIndex((edge) => v <= edge));
  return to[i - 1] + ((v - from[i - 1]) * (to[i] - to[i - 1])) / (from[i] - from[i - 1]);
};

export const contactGap = (strength) => Math.max(1500, Math.round((1013 - between(strength, STRENGTHS, KEY_CURVE)) * 100));
export const padForce = (strength) => Math.round(between(strength, STRENGTHS, PAD_CURVE));
export const pitchReading = (bend) => Math.round(bend < 0 ? PITCH_REST + bend * (PITCH_REST - 445) : PITCH_REST + bend * (640 - PITCH_REST));
export const modReading = (amount) => Math.round(MOD_REST - amount * (MOD_REST - 474));

export const shortestPress = (id, gap) => (id < KEYS ? gap / 1000 + 20 : 30);
export const SHORTEST_PAD_TOUCH = 40;
