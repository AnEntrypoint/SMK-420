export const REHEARSAL = 'No restore from SMK-420 to V016 is recorded as done on a keyboard.';
export const V016 = { url: 'https://yms-file-store.oss-cn-hongkong.aliyuncs.com/software/firmware/SMK-37Elite/SMK-37%20Elite_016.fwsc', page: 'https://www.m-vave.com/download', sha256: 'b2ee38abfef3ae922e4eecdb8a551e14345300ae6f270265feacd33b6ef99cb6', size: 705236, date: '28 December 2026' };
export const FLASHER = 'https://jvitkauskas.github.io/m-apps/flasher/guide/';

export const wayBack = () => `
<h2 id="way-back">Go back to V016</h2>
<p>One action does it: <strong>restore your own full backup</strong>, the one you made on V016 before you installed. It holds V016 itself, V016's settings and the mark V016 looks for, so V016 has no reason to erase your calibration. You need no file from the maker for this.</p>
<div class="state"><p><strong>Not proven.</strong> ${REHEARSAL} The steps come from <a href="${FLASHER}">M-Flasher's own guide</a> and our emulator model. Read them all before you install anything.</p></div>
<ol>
<li>Connect the keyboard and open M-Flasher. With SMK-420 running, click <b>CHOOSE ITS MIDI PORT</b>, pick the keyboard and click <b>SEND MESSAGE</b>. The keyboard asks <b>USB DOWNLOAD MODE?</b>: stop the loops, hold KNOB BANK and REC for one second and let go. If SMK-420 does not start, try holding KNOB BANK and REC, or OCTAVE-, while switching on. None of these has been recorded as tried on a keyboard.</li>
<li>Click <b>RESTORE FULL FLASH</b>, choose the .bin file of your backup (keep its .json beside it), and tick <b>Keep this unit's bootloader</b>.</li>
<li>Click <b>REVIEW &amp; RESTORE</b>. Check the summary: it must not write 0x0 to 0x3FFF or 0xC1000 to 0xC1FFF. Then click <b>WRITE … SECTORS</b> and leave the cable alone until it says it is done. Switch off and on.</li>
</ol>
<p>Then read a backup once more and <a href="rescue.html#check">check it against the old one</a>: the calibration must be the same in both.</p>
<p><strong>Never</strong> restore the backup of another keyboard, never use the factory reset, and do not write the plain V016 file over SMK-420. V016 erases the factory calibration at its first start if the mark of its data area is missing; this has happened to one keyboard.</p>
<p>What is shown, all in an emulator: a model of this restore brought back boot loader, pairing, calibration, data and wheel values, also after being cut and begun again, on earlier builds. M-Flasher says of itself that a restore keeps the unit's calibration; we have not checked that. If the write is cut while the first sector (0x4000) is blank, the emulator shows a keyboard with the maker's boot loader restarting for ever; with m-bootloader it stays reachable.</p>
<p>No MIDI installer can take you back: SMK-420 refuses every package of the maker over USB MIDI, before it erases anything.</p>`;
