export const PLAIN = {
  A1: 'The factory calibration was read wrongly and replaced by default curves without a word.',
  A2: 'A short MIDI message over USB could stop the sound and start an update.',
  A3: 'The same message could write to the update area.',
  A4: 'Another MIDI message could put the keyboard into the maker\'s USB start mode in the middle of a set.',
  A5: 'Two failed starts in a row ended with a dark screen and no word.',
  A6: 'A slow flash chip could make the firmware read garbage.',
  A7: 'Refusing a wrong update package could restart the keyboard.',
  A8: 'The press that confirms an update was also a playing gesture.',
  A9: 'V016 itself erases the calibration when the end mark of its data is missing.',
  A10: 'The rules for storing sets would have allowed the case of A9.',
  A11: 'The driver allowed erasing the sector with that end mark.',
  A12: 'One damaged number in the sound\'s memory could stop the keyboard or silence a sound.',
  A13: 'The pads had no limit on brightness.',
  A14: 'After days without a stop (6 to 26, depending on speed), a loop could hang the sound.',
  A15: 'At fast speeds with full swing, the arpeggio lost every second note.',
  A16: 'The clock on the MIDI jack came late behind a chord.',
  A17: 'After CLEAR ALL during an overdub, one undo was not enough.',
  A18: 'After 13 days the clock drifted against the beat.',
  A19: 'The beat light on the wrong beat. The check itself was mistaken.',
  A20: 'Without a USB cable, the firmware restarted the USB part every second. That could disturb screen and lights.',
};
export function stateOf(text) {
  if (/^closed|^clock closed/.test(text)) return 'closed';
  if (/^fixed in \w+ by reading/.test(text)) return 'changed, not yet shown to work';
  if (/^withdrawn/.test(text)) return 'was no fault';
  if (/^open/.test(text)) return 'open';
  return 'not closed';
}
