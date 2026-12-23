export const rescue = ({ repo }) => `
<h1>Back up, go back, and what to do when it goes wrong</h1>
<p>This page is for the SMK-37 Elite with the maker's firmware V016. Nothing here was checked for the SMK-37 Pro, the MKE-P37 or older versions such as V013 and V015.</p>
<div class="state"><p><strong>Going back from our firmware to V016 has not been shown to work yet.</strong> That is one reason why there is nothing to install. The steps come here when they have been tried and checked.</p></div>

<h2 id="never">Three things not to do</h2>
<ul>
<li><strong>Do not use the factory reset.</strong> What it does to the calibration has not been shown.</li>
<li><strong>Do not write the plain V016 file over another firmware.</strong> V016 looks for an end mark in its data. If the mark is missing, V016 erases the pairing and the factory calibration at its first start, and the block after them.</li>
<li><strong>Do not write a backup of another keyboard.</strong> The calibration belongs to one unit. Nobody can make it again.</li>
</ul>

<h2 id="backup">Make a full backup first</h2>
<p>Do it before you install any other firmware, also one that is not ours. It is the only copy of your calibration.</p>
<ol>
<li>Check that V016 is on the keyboard.</li>
<li>Read the whole memory with <a href="https://jvitkauskas.github.io/m-apps/flasher/guide/">M-Flasher</a>. Its guide shows every step. Reading is not meant to change anything. Do not press anything that writes or erases.</li>
<li>Read it a second time. Do not start the keyboard between the two readings.</li>
<li>Check both files below.</li>
<li>Keep the files in two places, one of them not on this computer.</li>
</ol>
<p>The file also holds your pairing and an identity of the unit. Never post it, not even in a bug report.</p>

<h3 id="check">Check your backup</h3>
<p>Choose both files at once. They stay on this device; the page sends nothing.</p>
<p><label for="backup">Two backup files</label><br><input type="file" id="backup" multiple></p>
<ul id="backup-result" role="status"></ul>
<p class="soft">The check looks at the size (1,048,576 bytes), at the mark of the calibration record at 0xC1224, at the end mark of V016's data at 0xEAFF8, and whether 0xC1000 to 0xC1FFF is the same in both files. It shows that a calibration record is there. It does not show that its values are right.</p>

<h2 id="see">What you see</h2>
<h3 id="no-backup">Another firmware is on the keyboard and there is no backup</h3>
<p>Read a full backup now. If another firmware was written over V016, do not start V016 on it first: that start is what erases. The backup may already lack the calibration; the check above tells you whether the record is there.</p>
<h3 id="stuck">V016 stays at "switching to update mode"</h3>
<p>Other owners have reported this. We have not tested it and have no steps we can answer for. Read a full backup before you write anything.</p>
<h3 id="one-note">Every key plays C, or nothing sounds, after going back to V016</h3>
<p>Other owners have reported it. The key data of V016 was probably overwritten by another firmware. Only your own full backup holds that data.</p>
<h3 id="wheels">The wheels do nothing after a repair</h3>
<p>Their values are not in the calibration record but beside it. Only a full backup holds them.</p>
<h3 id="bootloader">m-bootloader is installed</h3>
<p>It keeps one copy of the calibration, made once. It does not renew the copy, it does not hold the wheel values, and it does not repair a damaged record that still carries its mark. Its author describes it for an SMK-37 Pro, not for an Elite. An official V016 update replaces it. It does not take the place of a backup, and nobody should install it because of us.</p>
<p class="soft">Source: <a href="${repo}/blob/main/ANALYSIS.md">ANALYSIS.md</a>, the independent check of this firmware.</p>`;
