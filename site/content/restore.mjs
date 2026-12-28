export const REHEARSAL = 'No restore from SMK-420 to V016 has been rehearsed on a keyboard. No result is reported yet.';

export const wayBack = () => `
<h2 id="way-back">The way back to V016</h2>
<div class="state"><p><strong>Not proven.</strong> ${REHEARSAL} Decide before you install whether you can live with that.</p></div>
<p><strong>This page and no other MIDI installer can take you back.</strong> SMK-420 refuses every package of the maker over USB MIDI, before it erases anything. Its screen then says that the maker's firmware goes back only with your backup.</p>
<ol>
<li>You need your own full backup of this keyboard, read on V016 before you installed anything. <a href="rescue.html#make">How to make and check it</a>.</li>
<li>The keyboard must be in USB download mode. SMK-420 offers three ways, and none has been tried on a keyboard with these buttons: hold KNOB BANK and REC while switching on; hold OCTAVE- while switching on; or it goes there by itself after two starts that failed.</li>
<li>With M-Flasher, write your backup back and keep the boot loader that is on the keyboard. Never write a whole backup made under the maker's boot loader over a keyboard that has m-bootloader.</li>
<li>Start V016, then read the flash back and compare 0xC1000 to 0xC1FFF with your backup.</li>
</ol>
<p>Never write the plain V016 file, and never the backup of another keyboard. The owner of this project has a script for these steps that works with that one keyboard's own backup; it is not published, because it holds that keyboard's calibration.</p>
<p>What is shown so far, all in an emulator: a model of this restore brought back boot loader, pairing, calibration, data and wheel values, also after being cut and begun again, on earlier builds. The script itself has not been played there. With the maker's boot loader, a cut in the one moment while the first sector (0x4000) is blank leaves a keyboard that restarts for ever and says nothing on USB; with m-bootloader 3.1 it stays reachable.</p>`;
