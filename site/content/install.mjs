import { wayBack } from './restore.mjs';

const NEEDS = [
  'I have a full backup of this keyboard, made on V016, and it passed the check.',
  'I know that no auditor signed this build and that the way back is not proven.',
  'I accept that this keyboard may stop starting, or lose its factory calibration.',
];

const day = p => p.built;

export const installPage = ({ repo, packages, product, stock }) => {
  const data = JSON.stringify({ product, stock, packages }).replace(/</g, '\\u003c');
  const choice = (p, i) => `<p><label><input type="radio" name="pkg" value="${p.id}"${i ? '' : ' checked'}> <b>${p.title}</b>, version <a href="${repo}/commit/${p.commit}">${p.id}</a>, built ${day(p)} by <a href="${repo}/actions/runs/${p.run}">run ${p.run}</a>. ${p.says}</label><br><span class="soft sum">SHA-256 ${p.sha256}</span><br><a href="firmware/${p.file}">The file itself</a></p>`;
  return `<div class="text"><h1>Install SMK-420</h1>
<div class="state"><p><strong>This is an unproven build. No independent auditor has signed it.</strong> The installer on this page has never written to a real keyboard. The only way a package of ours has reached a real keyboard is M-Flasher in USB download mode, on one keyboard, on 26 December. Getting back to V016 is <a href="#way-back">not proven</a>. A mistake here can cost the factory calibration, which cannot be made again.</p></div>
<p>Only for the <strong>SMK-37 Elite</strong> with the maker's <strong>V016</strong>, or with SMK-420 already on it. Not for V013, V015, the SMK-37 Pro or the MKE-P37.</p>
<h2 id="before">Before</h2>
<ol>
<li>Make a full backup and check it: <a href="rescue.html#make">Back up and go back</a>.</li>
<li>Read <a href="#way-back">the way back</a> and have M-Flasher ready.</li>
<li>Use Chrome or Edge on a computer, a data cable without a hub, and close other programs that use MIDI. Do not press the factory reset, now or later.</li>
</ol>
<h2 id="installer">The installer</h2>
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
<p><strong>After the first start:</strong> before you play, switch off, hold KNOB BANK and REC, switch on, and see that M-Flasher finds the keyboard in download mode. This has never been tried on a keyboard. Then compare the calibration with your backup.</p>
<h2 id="stops">If it stops</h2>
<ul>
<li><strong>An install over V016 that is cut half way does not finish by itself.</strong> The keyboard goes to USB download mode, and a computer has to repeat the install: write the same file with M-Flasher. Shown in the emulator, never tried on a keyboard.</li>
<li>If it waits in update mode and answers this page, install the same package again.</li>
<li>If nothing answers at all, do not write anything you are not sure of. Your backup and <a href="#way-back">the way back</a> are what is left.</li>
</ul>
<h2 id="proof">What is proven and what is not</h2>
<table class="stack"><thead><tr><th>Thing</th><th>State</th></tr></thead><tbody>
<tr><th scope="row">Built and checked by the project's own machines</th><td>Yes, in an emulator. Firmware, controls, screen, link and bounds checks were right on f4b1fa3. The sound check of made-up extreme sets fails: such a set takes longer than its time and loses notes.</td></tr>
<tr><th scope="row">Independent auditor</th><td>Has signed no build.</td></tr>
<tr><th scope="row">Release and attestation</th><td>Neither package is a release, and neither has a build attestation. They are the files of the builds named above, copied unchanged.</td></tr>
<tr><th scope="row">f4b1fa3 on a keyboard</th><td>Never.</td></tr>
<tr><th scope="row">69b0144 on a keyboard</th><td>On one keyboard since 26 December, where little has been tried.</td></tr>
<tr><th scope="row">This web installer on a keyboard</th><td>Never. It was run against a simulated keyboard in a browser.</td></tr>
<tr><th scope="row">Install from V016</th><td>In the emulator. A cut half way needs a computer to repeat it.</td></tr>
<tr><th scope="row">Way back to V016</th><td>Not proven. See below.</td></tr>
<tr><th scope="row">Download mode by buttons</th><td>In the emulator only.</td></tr>
<tr><th scope="row">Calibration</th><td>SMK-420 does not write it. V016 itself erases it when the mark of its data area is missing, so never start V016 except from a whole backup of this keyboard.</td></tr>
<tr><th scope="row">Sound and timing</th><td>Not judged on a keyboard. In the emulator the heaviest set leaves very little time to spare.</td></tr>
<tr><th scope="row">Bluetooth, pedal, a KO, an MC-420</th><td>Not shown with the real things.</td></tr>
<tr><th scope="row">Wi-Fi and Ableton Link</th><td>A separate build that nobody has tried. It is not offered here, and these two packages hold no Wi-Fi.</td></tr></tbody></table>
<h2 id="contents">What is in which package</h2>
<p><strong>In f4b1fa3 and not on any keyboard yet</strong> (beyond 69b0144):</p>
<ul>
<li>Six faults of the controls repaired: the first note of ARP and NOTE REPEAT after a restart of the loops, volume effects of a first take, a bend held in steps, following the MC-420's beat, the greeting with USB and Bluetooth at once, a muted loop with a speed move.</li>
<li>RESAMPLE on its own loops: GLOBE and low F#.</li>
<li>LIGHT dims the button lamps too.</li>
<li>Follows an incoming MIDI clock by USB or Bluetooth. The code that follows an Ableton Link session is there, but without Wi-Fi nothing feeds it.</li>
<li>A burst of incoming MIDI is played without waiting; All Notes Off ends a computer's notes.</li>
<li>Twelve controls of its own under PARA for each sound; BAND and DIRT follow the knob under a held note.</li>
<li>Smaller repairs of Bluetooth, USB, restarting after a crash and the update loader.</li>
</ul>
<p><strong>In neither package:</strong> the clearer screen that is being worked on now; the inputs on GLOBE with low G# and A#; SCATTER; the further synth engines.</p>
${wayBack()}
<h2 id="other">Other installers</h2>
<p><strong>Do not let another installer update SMK-420.</strong> It answers like Melodee, so Melodee's installer offers an update that replaces it and clears its stored sets.</p></div>`;
};
