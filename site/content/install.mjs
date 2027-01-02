import { wayBack, V016, FLASHER } from './restore.mjs';

const NEEDS = [
  'I have a full backup of this keyboard, made on V016, and it passed the check.',
  'I know that no auditor signed this build and that the way back is not proven.',
  'I accept that this keyboard may stop starting, or lose its factory calibration.',
];

export const installPage = ({ repo, packages, product, stock }) => {
  const data = JSON.stringify({ product, stock, packages, v016: V016 }).replace(/</g, '\\u003c');
  const tested = packages[0];
  const choice = (p, i) => `<p><label><input type="radio" name="pkg" value="${p.id}"${i ? '' : ' checked'}> <b>${p.title}</b>, version <a href="${repo}/commit/${p.commit}">${p.id}</a>, built ${p.built} by <a href="${repo}/actions/runs/${p.run}">run ${p.run}</a>. ${p.says}</label><br><span class="soft sum">SHA-256 ${p.sha256}</span><br><a href="firmware/${p.file}">Download ${p.file}</a></p>`;
  return `<div class="text"><h1>Install SMK-420</h1>
<div class="state"><p><strong>Version ${tested.id} was installed on one SMK-37 Elite on 26 December. It came up as the SMK-420 USB audio and MIDI device, sounded a note, and its owner has used it to make a few casual tracks. No single feature was separately verified on it.</strong> No independent auditor has signed it. Going back to V016 is <a href="#way-back">not proven</a>. A mistake can cost the factory calibration, which cannot be made again.</p></div>
<h2 id="need">What you need</h2>
<ul>
<li>An <strong>SMK-37 Elite</strong> with the maker's <strong>V016</strong> on it. Not V013 or V015, not the SMK-37 Pro, not the MKE-P37.</li>
<li>A computer and a USB data cable, plugged in without a hub.</li>
<li><a href="${FLASHER}">M-Flasher</a>, a program by others. We have not audited it.</li>
<li>The package ${tested.file} from this page.</li>
<li>About half an hour, and the battery charged or the cable in.</li>
</ul>
<h2 id="steps">Step by step</h2>
<p>This is how it was done on the one keyboard: M-Flasher in USB download mode, which wrote only 0x04000 to 0x9CFFF and kept the boot loader and the calibration. It was run there as the command <code>m-flasher firmware</code>; the button names below are from <a href="${FLASHER}">M-Flasher's guide</a> for the same action.</p>
<ol>
<li><strong>V016 first.</strong> Check that the keyboard runs V016. If it does not, update it with the maker's own tools from <a href="${V016.page}">M-VAVE's download page</a> first.</li>
<li><strong>Download mode.</strong> Open M-Flasher, connect the keyboard and click <b>DOWNLOAD MODE</b>. With m-bootloader on the keyboard you can also hold SEQ REC while switching on. If M-Flasher asks to install a boot loader, say no.</li>
<li><strong>Back up first.</strong> Click <b>BACKUP FULL FLASH</b>, then <b>SAVE FULL BACKUP</b>. Do it twice and keep the .bin and .json files in two places. <a href="rescue.html#check">Check the two .bin files</a>: the calibration mark (0xC1224) and V016's mark (0xEAFF8) must be there, and both readings must hold the same calibration. Stop if the check says anything is wrong.</li>
<li><strong>Get the package</strong> below and check it: the installer box on this page says when size and SHA-256 are right, or compare the SHA-256 of your downloaded file yourself.</li>
<li><strong>Write it.</strong> Click <b>FLASH FIRMWARE</b>, <b>CHOOSE FILE</b>, pick ${tested.file}, then <b>REVIEW &amp; FLASH</b>. Check the summary: it must keep the boot loader and must not write 0xC1000 to 0xC1FFF. Click <b>WRITE … SECTORS</b> and do not unplug until it says it is done.</li>
<li><strong>Did it take?</strong> The keyboard restarts. The computer should show an SMK-420 USB audio and MIDI device (parts of it may still be named Melodee). Play a key: it sounds, and stops when you let go.</li>
<li><strong>Is the calibration still there?</strong> Before you play on, go to download mode again, save a new full backup and <a href="rescue.html#check">check it together with the old one</a>. The check must not report that they differ between 0xC1000 and 0xC1FFF. That they differ elsewhere is expected: the firmware changed.</li>
<li><strong>Check the way out.</strong> Switch off, hold KNOB BANK and REC, switch on, and see that M-Flasher finds the keyboard. This has never been tried on a keyboard.</li>
</ol>
${wayBack()}
<h2 id="v016">The maker's V016 file</h2>
<p>M-VAVE offers it itself: <a href="${V016.url}">SMK-37 Elite V016, direct from M-VAVE</a>, listed on <a href="${V016.page}">their download page</a>. This site does not copy it. You do not need it to go back with your own backup, and it is <strong>not a way back over SMK-420 by itself</strong>: it holds no calibration and none of V016's data, and whether V016 starts without erasing depends on what is left in the flash.</p>
<p>Choose the file you downloaded to check it (it stays on this computer). Its SHA-256 on ${V016.date} was <span class="sum">${V016.sha256}</span>, ${V016.size} bytes.</p>
<p><label for="vendor">V016 file</label><br><input type="file" id="vendor" accept=".fwsc"></p>
<p id="vendor-result" role="status"></p>
<h2 id="installer">The other way: the installer in this page</h2>
<p><strong>This installer has never written to a real keyboard.</strong> It was run against a simulated one. It sends the package over USB MIDI, for Chrome or Edge on a computer; close other programs that use MIDI. It does not make a backup: do steps 1 to 4 first, and steps 6 to 8 after.</p>
<div id="install-app">
${packages.map(choice).join('\n')}
<p id="pkg-state" role="status">This needs JavaScript. Nothing is checked yet.</p>
${NEEDS.map(n => `<p><label><input type="checkbox" class="need"> ${n}</label></p>`).join('\n')}
<p><button type="button" class="go quiet" id="find" disabled>Find the keyboard</button> <button type="button" class="go" id="install" disabled>Install</button></p>
<p id="device" role="status"></p>
<p><progress id="progress" max="100" value="0" hidden aria-label="Install progress"></progress></p>
<p id="status" role="status"></p>
</div>
<script type="application/json" id="packages">${data}</script>
<p>The page writes nothing unless the package matches its published SHA-256, size and name, the keyboard answers as one of the three things it accepts, and the update loader that starts is SMK-420's own. It never writes a boot loader and offers no file of your choice.</p>
<h2 id="stops">If it stops</h2>
<ul>
<li><strong>An install over V016 with this page's installer that is cut half way does not finish by itself.</strong> The keyboard goes to USB download mode, and a computer has to repeat the install: write the same file with M-Flasher. Shown in the emulator, never tried on a keyboard.</li>
<li>If it waits in update mode and answers this page, install the same package again.</li>
<li>With M-Flasher, connect again and write the same file again. If nothing answers at all, do not write anything you are not sure of; your backup and <a href="#way-back">the way back</a> are what is left.</li>
</ul>
<h2 id="proof">What is proven and what is not</h2>
<table class="stack"><thead><tr><th>Thing</th><th>State</th></tr></thead><tbody>
<tr><th scope="row">${tested.id} on a keyboard</th><td>One keyboard, since 26 December, installed from V016 with M-Flasher. It came up as the SMK-420 USB audio and MIDI device, a note sounded, and its owner used it to make a few casual tracks. No individual feature was separately verified: sounds, timing, loops, pads, screen, storing and Bluetooth are all <b>not separately tested</b>.</td></tr>
<tr><th scope="row">f4b1fa3 on a keyboard</th><td>Never.</td></tr>
<tr><th scope="row">cb5920a on a keyboard</th><td>Never. Its screen has never been seen on a keyboard.</td></tr>
<tr><th scope="row">b115f62 on a keyboard</th><td>Never. Nobody has listened to its new versions of the sounds and kits either: they were chosen by measurement.</td></tr>
<tr><th scope="row">177c4a2 on a keyboard</th><td>Never. Nobody has listened to its sounds and kits either: they were made by the rules of a sound design guide and chosen by measurement.</td></tr>
<tr><th scope="row">The installer in this page on a keyboard</th><td>Never.</td></tr>
<tr><th scope="row">Way back to V016</th><td>Not proven on a keyboard.</td></tr>
<tr><th scope="row">Download mode from SMK-420</th><td>In the emulator only.</td></tr>
<tr><th scope="row">Built and checked by the project's own machines</th><td>All four newer packages were built and played in an emulator. None passes every check: see the next rows. The sound check of made-up extreme sets failed on f4b1fa3: such a set takes longer than its time and loses notes. It fails on b115f62 and 177c4a2 too. 69b0144 has not been compared.</td></tr>
<tr><th scope="row">The full set of playing checks on 177c4a2</th><td>1,308 of 1,338 plays came out right at first (<a href="${repo}/actions/runs/53216677468">run 53216677468</a>). <b>Four required checks were among the others</b>: the beat taken from held keys, the speed, note length and pitch of a loop, loops of any length, and overdubbing. They and most of the rest had been written around the old sounds. Played with sounds that carry what they listen for, and for a few with an easier limit, the four pass (<a href="${repo}/actions/runs/53228265192">run 53228265192</a> and others). Still unclear: drumming through a tap, and NOTE REPEAT under a gate. Still wrong: where the keys go with an MC-420, where the test program cannot read the screen.</td></tr>
<tr><th scope="row">The full set of playing checks on b115f62</th><td>No required check fails; 1,313 of 1,338 plays came out right (<a href="${repo}/actions/runs/53145467532">run 53145467532</a>). Of the others, four were played again (<a href="${repo}/actions/runs/53154876296">run 53154876296</a>): three came out right, and <b>tapping the tempo was right at two of four start times</b>, where the screen can read 99.9 for 100. The rest were not played again.</td></tr>
<tr><th scope="row">The full set of playing checks on cb5920a</th><td>No required check fails (<a href="${repo}/actions/runs/52899633447">run 52899633447</a>, tests of 5e5f613). <b>Two required checks failed on this package as first written</b> (<a href="${repo}/actions/runs/52825414151">run 52825414151</a>) and pass, with what they ask unchanged, after their timing was moved: the flash of a loop\'s pad with an MC-420 read 50 ms early at one start time in twelve, and why is not explained; the notes of the rolled bass under a kick are told apart only at some moments, on the build before too. That run also had 31 lines of other, not required, checks reading FAIL, under 14 names. Thirteen of them turned on the start time and not on the build: each was also made to fail on ae52eba. They were given other sounds and set-ups, with what they ask unchanged, and played again on this package (<a href="${repo}/actions/runs/52920710550">run 52920710550</a>, tests of e4de703): no required check fails and <b>one line reads FAIL</b>, where the test program cannot read words on the MC-420 page. Two of the thirteen can still fail at one start time in eight: the length of a loop recorded under a gate, and a pad that flashes with its loop, where one flash reads about 50 ms off and why is not explained.</td></tr>
<tr><th scope="row">The full set of playing checks on f4b1fa3</th><td><b>Not passed.</b> Ten required checks fail (<a href="${repo}/actions/runs/52383399075">run 52383399075</a>). The cause of each was not established on that build. These did not come out as expected:<ul><li>the pitch and mod wheels, alone and with a KO;</li><li>ending one recording by pressing the next empty pad, alone and with a KO;</li><li>setting the level of a loop with the faders under FADER BANK;</li><li>changing speed, note length and pitch of the loops under SEQ;</li><li>choosing what a movement changes under PARA;</li><li>the arpeggio staying with its sound;</li><li>holding PARA, coming from a dub sound and back, with an MC-420;</li><li>the controls inside a sound under PARA.</li></ul></td></tr>
<tr><th scope="row">Computing time in 177c4a2</th><td>In the heaviest test, up to 589 millionths of a second on the first core and 503 on the second. A block of sound is missed at 725, and none was missed in the emulator. Not proven on a keyboard.</td></tr>
<tr><th scope="row">Computing time in b115f62</th><td>In the heaviest test, up to 570 millionths of a second on the first core and 494 on the second, or 549 and 498 with the soft, hard and wild versions. A block of sound is missed at 725, and none was missed in the emulator. Not proven on a keyboard.</td></tr>
<tr><th scope="row">Computing time in cb5920a</th><td><b>Over our own line in the heaviest test.</b> With 13 notes, 12 drums and 96 movements at once the build of this package measured up to 556 millionths of a second on the first core and 479 on the second, where our line was 445; the same sound code before the input switch measured up to 568 and 502 over six start times. This was decided on purpose, to have the right sounds at switch-on. A block of sound is missed at 725, and none was missed in the emulator. In that heaviest test only, the overload guard of that earlier build let up to <b>3 quiet note tails</b> go, played parts at half rate, narrowed them and dulled drums; that was not counted again on this package. The computing time with an input switched through the effects is not measured. Not proven on a keyboard, and nobody has listened to it there.</td></tr>
<tr><th scope="row">Known faults of cb5920a, b115f62 and 177c4a2</th><td>Seen in the emulator or the code, not fixed:<ul><li>Two warnings are still terse: SAVE THEN OFF ON (save, then switch off and on again) and SAVE WAIT 30S RESTART (save, wait 30 seconds, then switch off and on).</li><li>The computer\'s sound switched through the effects (GLOBE and G# or A#) has never played: the emulator sends no sound in by USB. A music program that sends back what it records from the keyboard would then feed back.</li><li>With SCALE off, PITCH counts every semitone but the sound takes the nearest clean interval, so the screen can say -6 while -7 sounds.</li></ul></td></tr>
<tr><th scope="row">Faults to expect in ${tested.id}</th><td><b>Inferred from the code and the emulator, not tried on a keyboard:</b><ul><li>The pitch wheel pushed down bends only about 0.7 semitones instead of two, and the mod wheel reaches only part of its range.</li><li>The saved set is not loaded at switch-on: the screen shows the first family\'s sounds, but other start sounds play, without their sends, and FX is lit.</li><li>A loop's FILTER turned forward does not high-pass.</li><li>ROLL turned on late may never start.</li></ul>cb5920a, b115f62 and 177c4a2 change all of these. f4b1fa3 has all of these.</td></tr>
<tr><th scope="row">Independent auditor</th><td>Has signed no build.</td></tr>
<tr><th scope="row">Release and attestation</th><td>No package here is a release, and none has a build attestation. They are the files of the builds named here, copied unchanged.</td></tr>
<tr><th scope="row">Calibration</th><td>SMK-420 does not write it. V016 itself erases it when the mark of its data area is missing.</td></tr>
<tr><th scope="row">A KO, an MC-420, a pedal</th><td>Not shown with the real things.</td></tr>
<tr><th scope="row">Wi-Fi and Ableton Link</th><td>A separate build that nobody has tried. It is not offered here, and the packages here hold no Wi-Fi.</td></tr></tbody></table>
<h2 id="contents">What is in which package</h2>
<p><strong>In f4b1fa3, cb5920a, b115f62 and 177c4a2, and not on any keyboard yet</strong> (beyond ${tested.id}):</p>
<ul>
<li>Six faults of the controls repaired: the first note of ARP and NOTE REPEAT after a restart of the loops, volume effects of a first take, a bend held in steps, following the MC-420's beat, the greeting with USB and Bluetooth at once, a muted loop with a speed move.</li>
<li>RESAMPLE on its own loops: GLOBE and low F#.</li>
<li>LIGHT dims the button lamps too.</li>
<li>Follows an incoming MIDI clock by USB or Bluetooth. The code that follows an Ableton Link session is there, but without Wi-Fi nothing feeds it.</li>
<li>A burst of incoming MIDI is played without waiting; All Notes Off ends a computer's notes.</li>
<li>Twelve controls of its own under PARA for each sound; BAND and DIRT follow the knob under a held note.</li>
<li>Smaller repairs of Bluetooth, USB, restarting after a crash and the update loader.</li>
</ul>
<p><strong>In cb5920a, b115f62 and 177c4a2:</strong></p>
<ul>
<li>The <a href="screens.html">new screen</a> that says in plain words what the controls and buttons do. ${tested.id} and f4b1fa3 draw the older picture screen.</li>
<li>The pitch wheel bends its full two semitones down, and the mod wheel reaches its end.</li>
<li>A loop's FILTER turned forward high-passes.</li>
<li>ROLL starts on the first beat that goes by; turned on in a break, it waits for what is played next.</li>
<li>On the STORE page one click of knob 1 or knob 8 is one step.</li>
<li>Short notices say in words what happened.</li>
<li>At switch-on the sounds the screen names are the ones that play, with their sends. They differ from what ${tested.id} plays at switch-on.</li>
<li>GLOBE with G# or A# sends the left or right side of the sound the computer plays by USB through the effects.</li>
<li>UNDO with PLAY also lets go the notes held on a KO.</li>
<li>TONE on the FX page rests at -30.</li>
<li>Changes that save computing time.</li>
</ul>
<p><strong>In b115f62 and 177c4a2:</strong></p>
<ul>
<li>Your own controls on knobs 5 to 8: hold a button, pad or drum key, turn its control, tap KNOB BANK. They are gone at power-off, CLEAR ALL or loading a set.</li>
<li>BUILD: KNOB BANK and knob 6 make a build-up, and a tap on KNOB BANK drops it.</li>
<li>The best range of a sound's knob in green.</li>
<li>Three more PSY kits, so that every family has four.</li>
</ul>
<p><strong>Only in b115f62:</strong></p>
<ul>
<li>Soft, hard and wild versions of every sound and kit in place of different ones: under PATCH, press the same pad again. ENERGY (PATCH and knob 2) chooses between them.</li>
</ul>
<p><strong>Only in 177c4a2</strong>, the build that the controls page, the sounds and the videos on this site show:</p>
<ul>
<li>Four different sounds or kits on every pad, 256 sounds and 64 kits in all: under PATCH, press the same pad again. The first sound of each pad was tuned anew too.</li>
<li>ENERGY works on whatever sounds you chose: PATCH and knob 2 go smoothly from calm to wild, PATCH and knob 3 switch between SOFT, MEDIUM and HARD.</li>
<li>Sets stored with b115f62 load, but where one holds a soft, hard or wild version, the second, third or fourth sound of that pad plays.</li>
</ul>
<p><strong>Not shown to work in any package:</strong> the inputs on GLOBE with low G# and A#, which need an MC-420; SCATTER; the further synth engines.</p>
<h2 id="other">Other installers</h2>
<p><strong>Do not let another firmware's installer update SMK-420.</strong> It answers like Melodee, so Melodee's installer offers an update that replaces it and clears its stored sets.</p></div>`;
};
