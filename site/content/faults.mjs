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
  A21: 'When a computer is connected but does not read, a note can go on sounding on outside gear.',
  A22: 'One mark on the loop drawing could be in the wrong place for a moment.',
  A23: 'A note held over USB or Bluetooth goes on sounding when that connection is lost.',
  A24: 'A drum struck just before a take ends sounds twice in the first round, 8 ms apart.',
  A25: 'In an hour of random playing, 125 blocks of sound came late in an older build.',
  A26: 'If the second processor stalls, one block of sound can be mixed from unfinished parts: a click.',
  A27: 'If the sound has stopped, storing a set could hang the keyboard for good.',
  A28: 'Storing a set can cut off held notes from outside and the tail of the echo.',
  A29: 'A stored start state that leads to a fault would stop every later start.',
  A30: 'While overdubbing, a drum struck a little early can sound twice.',
  A31: 'After many stores, what was stored last was not found again at switch-on.',
  A32: 'With no pedal plugged in, notes might stay held by themselves; a pedal held at switch-on works the wrong way round.',
  A33: 'Some high notes of STAB and PAD bring false tones with them.',
  A34: 'The noise of ride, open hat and clap repeats. With a long decay this may be heard as a flutter.',
  A35: 'A USB cable to a computer that reads no MIDI stops the Bluetooth link to an MC-420 after a while.',
  A36: 'If the power goes at a bad moment while a new pairing is stored, the keyboard has to be paired again.',
  A37: 'A knob turned at the moment a set loads can spoil the recorded movement of that knob, and other memory with it.',
  A38: 'The buttons meant to open download mode at switch-on did nothing. Holding &lt; at switch-on, meant to leave out the stored start state, did nothing either. Until a real keyboard has shown the change, do not count on buttons at switch-on as a way back.',
  A39: 'The small start program read the wrong buttons for its own way back.',
  A40: 'A phrase opened while a set loads could be mixed with the phrase of that set.',
  A41: 'Both processors take their work from one list. If one does not see in time what the other has taken, both do the same piece: a burst of noise, or a track that starts again.',
  A42: 'One late answer on USB was taken for a pulled cable. MIDI over USB would then stop for a second or more, and notes held over USB would end.',
};
export function stateOf(text) {
  if (/^closed|^clock closed/.test(text)) return 'closed';
  if (/^fixed in \w+( \(\w+\))? by reading/.test(text)) return 'changed, not yet shown to work';
  if (/^withdrawn/.test(text)) return 'was no fault';
  if (/^open.*Stays open until the real keyboard has shown it/.test(text)) return 'open: mended and tried in the emulator, not yet on a real keyboard';
  if (/^open/.test(text)) return 'open';
  return 'not closed';
}
