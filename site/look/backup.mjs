export const SIZE = 1048576, RECORD = 0xC1224, MARK = 0xEAFF8, FROM = 0xC1000, TO = 0xC2000;
const word = (bytes, at, text) => [...text].every((c, i) => bytes[at + i] === c.charCodeAt(0)) && bytes[at + text.length] === 0;

export async function judge(files) {
  const says = [], good = text => says.push(['right', text]), bad = text => says.push(['wrong', text]), stop = text => says.unshift(['stop', text]);
  if (files.length > 2) { bad('You chose ' + files.length + ' files. Choose exactly two readings of the same keyboard.'); return says; }
  const read = [];
  for (const { name, size, bytes } of files) {
    if (size !== SIZE) { bad(name + ': ' + size.toLocaleString('en') + ' bytes. A full backup has 1,048,576.'); continue; }
    const all = await bytes(), record = word(all, RECORD, 'trimdat'), mark = word(all, MARK, 'usrdata');
    read.push({ name, record, mark, all, part: all.slice(FROM, TO) });
    good(name + ': the size is right.');
    if (record) good(name + ': a calibration record is there.'); else bad(name + ': there is no calibration record.');
    if (mark) good(name + ': the end mark of V016\'s data is there.'); else bad(name + ': the end mark of V016\'s data is missing.');
  }
  if (read.some(r => r.record && !r.mark)) stop('Do not start V016 on this keyboard. The calibration is still there, but the end mark is missing, and the start of V016 would erase it. Keep this file.');
  if (read.length && read.every(r => !r.record)) stop((read.length === 2 ? 'These files hold' : 'This file holds') + ' no calibration. Do not throw away an older backup for ' + (read.length === 2 ? 'them.' : 'it.'));
  if (files.length < 2) bad('Only one file. Choose two readings at once, so that they can be compared.');
  else if (read.length === 2) {
    const same = read[0].part.every((b, i) => b === read[1].part[i]);
    if (!same) bad('The calibration differs between the two files. Read the keyboard again.');
    else if (read.every(r => r.record)) good('Both files hold the same calibration.');
    const other = same ? read[0].all.findIndex((b, i) => b !== read[1].all[i]) : -1;
    if (other >= 0) bad('The two files differ outside the calibration, first at 0x' + other.toString(16).toUpperCase() + '. Two readings with no start in between should be the same. Read the keyboard again.');
  }
  return says;
}
