import { panel, drawing } from '../panel.mjs';
import { rescue } from './rescue.mjs';
import { installPage } from './install.mjs';
import { prominent, gallery, newScreen, screensPage } from './screens.mjs';
import { filmsPage } from './films.mjs';
import { PLAIN, stateOf } from './faults.mjs';
import { DEMOS } from './demos.mjs';
import { FAMILIES } from './controls.mjs';

const setups = `<fieldset class="choice"><legend hidden>Setup</legend><label><input type="radio" name="setup" value="alone" checked>Alone</label><label><input type="radio" name="setup" value="ko">With a KO</label><label><input type="radio" name="setup" value="mc">With an MC-420</label></fieldset>`;
const power = '<button type="button" class="go" data-power aria-pressed="false">Switch on</button>';
const showButton = (id, text = 'Show me') => `<button type="button" class="go quiet show" data-show="${id}" aria-label="${text}: ${NAMES[id]}">${text}</button>`;
const NAMES = Object.fromEntries(DEMOS.map(d => [d.id, d.title]));
const HOLD = `To hold a button with a mouse, press it longer than SECONDS seconds: it stays held. Press it again to let go. On a computer keyboard, Shift and Enter hold it and let it go.`;
const introFor = newest => 'The panel runs the firmware\'s own code for controls, screen, lights and sound. It does not run the chip: load, Bluetooth and flash memory behave differently on a keyboard. What it plays and shows is in the newest package, ' + newest + ', which has never been on a keyboard. <a href="install.html#contents">What each package has</a>. The build that runs on one keyboard has older sounds and draws an older screen.';

export const pages = c => {
  const { facts, demos, esc, repo, commit, date, analysis, changes, partsHtml, install, kb, screens } = c;
  const tested = install.packages[0].id, newest = install.packages.at(-1).id, intro = introFor(newest);
  const demo = id => demos.find(d => d.id === id);
  const live = text => `<div class="live"><div class="bar">${power}<p id="caption" role="status">${text}</p></div><a class="skip here" href="#after">Skip the panel</a>${panel('ready.png', c.brief, c.start)}</div><p class="text soft" id="after" tabindex="-1">${intro} It is not finished.</p>`;
  const dock = text => `<div id="dock"><button type="button" id="dock-name" aria-expanded="false" aria-controls="says"></button><div id="says" class="part" aria-live="polite"><p class="soft">${text}</p></div><div id="large" aria-hidden="true"><canvas width="240" height="240"></canvas><img src="ready.png" width="240" height="240" alt=""></div></div>`;
  const hold = HOLD.replace('SECONDS', facts.tapMs / 1000);
  if (analysis.signed) throw new Error('The analysis is signed: rewrite what the site says about proof before publishing it.');

  return [
{ path: 'index.html', nav: '', title: 'SMK-420, firmware for the M-VAVE SMK-37 Elite', description: 'Sixteen loops, 256 sounds, 64 drum kits and dub effects on the SMK-37 Elite. Try the panel in the browser. An unproven build can be installed.',
body: `<h1>SMK-420, firmware for the M-VAVE SMK-37 Elite</h1>
<p class="text lead">Drums on the lowest keys, bass, lead, stab and pad on the others, sixteen loops on the pads. 256 sounds and 64 drum kits to choose from. Hold a button and the knobs and low keys change their work: with FX held, low E freezes the reverb. </p>
<div class="state"><p><strong>You can install it, but it is not proven. No independent auditor has signed it, and the way back to V016 is not proven.</strong> <a href="install.html">Read this, then install</a></p></div>
<h2 id="screen">The screen at switch-on and at rest</h2>
<div class="text">${newScreen({ tested, newest })}</div>
${gallery(prominent(screens))}
<p><a href="screens.html">All ${screens.length} screen pictures</a></p>
<ul class="tasks first">
<li><button type="button" class="go quiet show" data-show="loop">Record a loop</button></li>
<li><button type="button" class="go quiet show" data-show="echo">Throw an echo</button></li>
<li><button type="button" class="go quiet show" data-show="dub">Hear a dub loop</button></li>
<li><a href="videos.html">Watch the lessons</a></li>
<li><a href="install.html">Install</a></li>
<li><a href="rescue.html">Backup, maker's V016</a></li>
</ul>
${live('A button with ▶ shows it here, with sound. Or touch a control to read what it does.')}
<div class="bar">${setups}<p class="soft">KO: a KO II or EP-40 on the MIDI jack. MC-420: our other instrument, not shown working together yet.</p></div>
${dock(`Touch a control on the panel. Its taps, holds and turns appear here. ${hold}`)}
<div class="state"><p>Build 69b0144 was flashed to one keyboard on 26 December, came up as SMK-420 USB audio and MIDI, sounded a note, and was used to make a few casual tracks. No single feature was separately verified there, and our audit has not signed it. V016 is the maker's firmware; the way back to it is not proven. The page keeps its sound (${kb('live.wasm')} KB) for use without a connection.</p></div>` },

{ path: 'play.html', nav: 'Play', title: 'Ways to play', description: 'A first loop, a dub set, a drop, playing with a KO.',
body: `<h1>Ways to play</h1>
<div class="text">
<h2 id="first">A first loop</h2>
<ol><li>${esc(demo('loop').short)} The first loop sets the tempo. ${showButton('loop')}</li>
<li>Press the next empty pad, the one with a faint red light, and play the upper keys. Press it again.</li>
<li>Tap PATCH for another sound: BASS, LEAD, STAB, PAD. Fill another pad.</li>
<li>${esc(demo('mute').short)} ${showButton('mute')}</li>
<li>A mistake? Tap &lt;. ${showButton('undo')}</li>
<li>${esc(demo('keep').short)} ${showButton('keep')}</li></ol>
</div>
${live('Press "Show me" where you see it. The panel plays that step with sound.')}
<div class="text">
<p class="soft">${hold}</p>
<h2 id="dub">A dub set</h2>
<ol><li>${esc(demo('dub').short)} ${showButton('dub')}</li>
<li>Turn K2 for echo on the sound in hand, K1 for reverb. Hold FX and turn K2 for longer echoes, K4 for darker ones.</li>
<li>${esc(demo('echo').short)} ${showButton('echo')}</li>
<li>Hold FX and low C to throw the same sound to the reverb. Hold low F to cut the bass.</li>
<li>Hold GLOBE and low D: everything is silent, the echoes ring on. Let go and it is back.</li>
<li>Mute the drums, throw one chord, bring them back.</li></ol>
<h2 id="store">Keep a set</h2>
<ol><li>${esc(demo('store').short)} ${showButton('store')}</li><li>Hold GLOBE, choose the place with K8, press low A: it is loaded. Loops that play are replaced; &lt; brings them back.</li></ol>
<h2 id="rolling">A rolling bass</h2>
<ol><li>Record four kicks on one pad.</li><li>With BASS in hand, tap ARP and hold a key. ROLL plays the three sixteenths between two kicks.</li><li>Hold ARP and turn K1 forward. The bass goes on when you let go.</li><li>Turn K4 slowly to open the filter. The movement repeats until you turn the knob again.</li></ol>
<h2 id="drop">A drop</h2>
<ol><li>${esc(demo('drop').short)} ${showButton('drop')}</li><li>Turn more knobs while KNOB BANK is held: CLOUD, ROLL, NOISE, SHIMMER. One tap takes them all away.</li><li>${esc(demo('build').short)} ${showButton('build')}</li></ol>
<h2 id="hand">Your own four knobs</h2>
<ol><li>${esc(demo('hand').short)} ${showButton('hand')}</li><li>It works with every button, and with a pad or a drum key held. The next control goes to knob 6, then 7, then 8.</li><li>Do the same again to free the knob. At switch-off, with CLEAR ALL and when a set is loaded, all four are free.</li></ol>
<h2 id="four">Four sounds on every pad</h2>
<ol><li>Hold PATCH and press the pad of the sound you have: its second sound. Again: the third, the fourth, and back to the first. The screen names all four.</li></ol>
<h2 id="energy">Calm to wild</h2>
<ol><li>Hold PATCH and turn K2, ENERGY. Left is calmer, right is wilder, for bass, lead, stab, pad and the drums at once, while the loops play on.</li><li>Or switch it: K3, ENERGY STEP, jumps between SOFT, MEDIUM and HARD for everything at once.</li><li>In the middle, or at MEDIUM, everything is as you set it.</li></ol>
<h2 id="ko">With a KO II or an EP-40</h2>
<p class="state">The notes and the clock are checked in the emulator. Nobody has played it with a real KO yet.</p>
<ol><li>Connect MIDI OUT of the keyboard to MIDI IN of the KO with a 3.5 mm cable. Set the KO to take clock and notes on channel 1.</li>
<li>Record a loop on the keyboard. The KO starts with it.</li>
<li>${esc(demo('ko').short)} ${showButton('ko')}</li>
<li>Hold GLOBE and press low D# too, and all 37 keys play the KO.</li>
<li>SEQ PLAY stops both. Press again: both start on the next bar.</li></ol>
<h2 id="mc">With an MC-420</h2>
<p class="later">The two are planned to play as one over Bluetooth: one tempo, the BT button turns knobs and keys over to the MC-420. The code is written, but the two have not been shown playing together. In the emulator, a stand-in answers for the MC-420. <a href="proofs/">What was right with it</a>.</p>
</div>` },

{ path: 'videos.html', nav: 'Videos', films: true, title: 'Videos', description: 'Video lessons for the SMK-420: a quick start, then every button, knob and key.',
body: filmsPage({ esc, repo }) },

{ path: 'controls.html', nav: 'Controls', title: 'Controls', description: 'Every control of the SMK-37 Elite with this firmware: tap, hold, hold and turn, in each setup.',
body: `<h1>Controls</h1>
${live('Touch a control to read what it does.')}
<div class="bar">${setups}<p><a href="sheet.html">All of it on one printed page</a></p></div>
${dock('Touch a control on the panel, or read on.')}
<h2>Rules that hold everywhere</h2>
<ul class="text"><li>On this page: ${hold}</li>
<li>A tap is shorter than ${facts.tapMs / 1000} seconds. A tap switches; a hold lasts as long as your finger.</li>
<li>Hold a button and press a low key: it chooses. If you played drums in the last ${facts.drummingMs / 1000} seconds, hold the button for ${facts.holdMs / 1000} seconds first; before that, the key is still a drum. With FX it is quicker.</li>
<li>Hold a button and the knobs change their work. Let go, and they are back.</li>
<li>"At switch-on" gives the value with the first sound, ${c.start.lines[2]}. Other sounds start with other values.</li>
<li>Knobs move from the value they have. Nothing jumps. Turn fast for more.</li>
<li>"Coming" means: the panel on this page has it, but it has not yet been played right in the emulator, with the whole firmware. Either a check of it ended wrong, or no test has played it. The cause can be the firmware or the check itself. What has no mark was right there, not on a keyboard. The marks are made from <a href="proofs/">the list of every function and its proof</a>.</li>
<li>While a loop plays, the movement of most knobs repeats, exactly as long as the loop. Turn the knob again to replace it. Movements made with KNOB BANK do not repeat.</li>
<li>Held a pad or a button by mistake? &lt; takes back the last ${facts.undo} changes of the loops.</li></ul>
${partsHtml}` },

{ path: 'screens.html', nav: 'Screens', title: 'Screens', description: 'The screens of the newest build as pictures, with what it shows and where the picture comes from.',
body: screensPage({ list: screens, tested, newest, repo }) },

{ path: 'sound.html', nav: 'Sound', title: 'Sound', description: 'Hear the sounds and drum kits, played by the firmware\'s own sound code in the browser.',
body: `<h1>Sound</h1>
<p class="text">Press a name to hear it. The firmware's own sound code plays in your browser, dry, as it starts: no effects added. It is not a recording of the keyboard.</p>
<div class="bar"><button type="button" class="go quiet" data-power aria-pressed="false">Switch on</button><p id="caption" role="status">${kb('live.wasm')} KB, loaded once.</p></div>
<h2 id="sounds">Sounds</h2>
<p class="text">Hold PATCH: K1 turns the pages, a pad chooses. Each pad has four sounds: press it again for the next. ${c.proof.row('pad@patch') ? '' : '<strong class="mark">Coming.</strong> The panel here has these sounds and kits; choosing them has not yet been played right with the whole firmware in the emulator. '}A sound comes here when it has passed our measurements. A dash is a pad that is still dark. Notes at once: BASS ${facts.notesOf[0]}, LEAD ${facts.notesOf[1]}, STAB ${facts.notesOf[2]}, PAD ${facts.notesOf[3]}.</p>
${facts.sounds.map((list, f) => `<h3>${FAMILIES[f]}</h3>${list.some(Boolean) ? `<div style="overflow-x:auto" tabindex="0" role="region" aria-label="Sounds of ${FAMILIES[f]}"><table style="table-layout:fixed;min-width:46rem"><tbody>${['BASS', 'LEAD', 'STAB', 'PAD'].map((kind, k) => `<tr><th scope="row">${kind}, pads ${k * 4 + 1} to ${k * 4 + 4}</th>${list.slice(k * 4, k * 4 + 4).map((n, p) => `<td>${n ? [n, ...facts.moreSounds[f][k * 4 + p]].map((name, t) => `<button type="button" class="go quiet" data-hear="sound ${f} ${k * 4 + p} ${t}">${esc(name)}</button>`).join('<br>') : '–'}</td>`).join('')}</tr>`).join('')}</tbody></table></div>` : '<p class="text">No sound has passed yet.</p>'}`).join('\n')}
<h2 id="inside">With PARA held</h2>
<p class="text">${c.bankMark}Each sound has its own twelve controls under PARA, the ones that change it most. The tables show the first sound of each pad; for the other three the screen names them. <a href="controls.html#para">What each one does</a>.</p>
${c.bankTables}
<h2 id="drums">Drum kits</h2>
<p class="text">Page KITS. Each pad has four kits: press it again for the next. Each kit has its own twelve drums on the lowest keys, from low C up.</p>
${facts.kits.map((k, p) => k.name ? `<h3>Pad ${p + 1}: ${esc(k.name)}</h3>${[k, ...k.more].map((m, t) => `<p class="text"><button type="button" class="go quiet" data-hear="kit ${p} ${t}" aria-label="Kit ${esc(m.name)}">${esc(m.name)}</button> ${m.drums.map(esc).join('; ')}.</p>`).join('')}` : '').join('\n')}
<h2 id="recordings">Recordings</h2>
<p class="text">Played by the whole firmware in an emulator. The version stands beside each; its sounds are those of the newest package. The notes came over USB from a computer; they are not loops made on the keyboard. The sound is still being worked on, and nobody has judged these by ear yet. Two faults of the sound are known: false tones in high stabs and pads, and long cymbals that repeat (<a href="state.html#faults">A33, A34</a>). They need a connection.</p>
<ul class="pieces">${c.tapes.pieces.map(t => `<li><div><b>${t.title}</b><span>${t.bpm} BPM, ${t.length.toLowerCase()}, version <a href="${repo}/commit/${t.build}">${t.build}</a></span></div><audio controls preload="none" src="${t.file}.mp3" aria-label="${t.title}"></audio></li>`).join('')}</ul>
<h2 id="moves">In a loop</h2>
<ul class="tasks"><li><a href="play.html#dub"><b>A dub loop, built step by step</b></a></li><li><a href="play.html#first"><b>A first loop</b></a></li><li><a href="play.html#drop"><b>A drop</b></a></li></ul>` },

{ path: 'rescue.html', nav: 'Backup, V016', title: 'Backup and V016', description: 'Backup, V016 and what not to do, for the SMK-37 Elite.',
body: `<div class="text">${rescue({ repo })}</div>` },

{ path: 'install.html', nav: 'Install', title: 'Install', description: 'Install SMK-420 on an SMK-37 Elite: unproven, what is shown and what is not, and the way back.', installer: true,
body: installPage({ repo, ...install }) },

{ path: 'connect.html', nav: 'Connect', title: 'Connections: MIDI, clock, USB, Bluetooth', description: 'What goes in and out of the SMK-37 Elite with this firmware.',
body: `<h1>Connections</h1>
<p class="text">What the present build does. No feature below was separately verified on a keyboard. Only the older build 69b0144 has been flashed: it came up as SMK-420 USB audio and MIDI, a note sounded, and it was used to make a few casual tracks.</p>
<table class="stack"><thead><tr><th>Socket</th><th>Does</th><th>Does not</th></tr></thead><tbody>
<tr id="jack"><th scope="row">MIDI OUT, 3.5 mm</th><td>Clock from switch-on. Start with the first loop, stop with SEQ PLAY. Notes for a KO on channel 1 while &gt; is lit.</td><td>Notes of the inner sounds are not sent.</td></tr>
<tr id="usb-audio"><th scope="row">USB-C, audio</th><td>Stereo to and from the computer, 44,100 Hz, 16 or 24 bit, without a driver.</td><td>The sound from the computer cannot be recorded into a loop.</td></tr>
<tr id="usb-midi"><th scope="row">USB-C, MIDI</th><td>The same clock, start, stop and KO notes as the jack. An incoming MIDI clock is followed, by USB or Bluetooth, in every package but 69b0144.</td><td>Not tried with a real computer on a keyboard.</td></tr>
<tr id="bluetooth"><th scope="row">Bluetooth</th><td>The same MIDI, as a Bluetooth MIDI device named SMK-420.</td><td>Never tried with a real keyboard. No sound over Bluetooth.</td></tr>
<tr id="audio"><th scope="row">AUDIO, 3.5 mm</th><td>The whole sound in stereo. Level: hold GLOBE and move FADER4.</td><td></td></tr>
<tr id="pedal"><th scope="row">SUSTAIN</th><td>Holds the notes of the sound in hand, not the drums.</td><td>Never tried with a real pedal. See fault <a href="state.html#faults">A32</a>.</td></tr></tbody></table>
<div class="text"><h2 id="name">The name on your computer</h2><p>By USB and Bluetooth the keyboard shows up as SMK-420. Bluetooth adds four characters that tell two keyboards apart. Only while an update is written does it call itself "Melodee SMK-37 Update", after the firmware its platform comes from.</p>
<h2 id="clock">Clock</h2><p>Tempo ${facts.bpmLowest} to ${facts.bpmHighest} BPM. Tap GLOBE four times, or hold GLOBE and turn K3 in steps of 0.1. If no tempo was set, the first loop sets it. With a MIDI clock coming in, the keyboard takes its tempo (not in 69b0144; the MC-420 goes first). Following an Ableton Link session needs the Wi-Fi build, which nobody has tried and which is not offered here.</p>
<h2 id="ko-notes">Notes to a KO</h2><p>The 12 lowest keys send notes 36 to 47 on channel 1. With the drums off (GLOBE and low D#), all 37 keys send notes 36 to 72, and the pitch wheel is sent too. Hold &lt; and press SEQ PLAY for all notes off.</p></div>` },

{ path: 'state.html', nav: 'What works', title: 'What works and what does not', description: 'Checks that ran on this build, load, faults found, what is missing, what is new.',
body: `<h1>What works and what does not</h1>
<p class="text">This page is made from the source, version <a href="${repo}/commit/${commit}">${commit.slice(0, 7)}</a>, ${date}. The build stops if a control of the firmware has no text here, or a text has no control.</p>
<h2 id="checks">Checked in this build</h2>
<p class="text">Each of these was played on the firmware's own code just before this page was published, and ended as told.</p>
<ul class="text">${demos.map(d => `<li>${esc(d.title)}</li>`).join('')}</ul>
${analysis.cases ? `<h2 id="cases">Played on the whole firmware</h2>
<p class="text">In the emulator, with version <a href="${repo}/commit/${analysis.cases[1]}">${analysis.cases[1]}</a>: ${analysis.cases[0]} cases of playing without an MC-420, ${analysis.cases[2]} right, ${analysis.cases[3]} wrong. ${analysis.cases[4]} cases with an MC-420 have not been played yet.</p>` : ''}
<h2 id="proof">Every function, played</h2>
<p class="text">The whole firmware, built from version <a href="${repo}/commit/${c.played.commit}">${c.played.commit.slice(0, 7)}</a>, was played in the emulator, not on a keyboard. Each function counts once for each way of connecting. <a href="proofs/">Every function, its checks, its last run and its history</a>.</p>
<table class="stack"><thead><tr><th>Keyboard</th><th>Functions</th><th>Right</th><th>Wrong</th><th>Not known</th><th>Proven</th></tr></thead><tbody>
${c.tally.map(t => `<tr><th scope="row">${t.group}</th><td>${t.all} functions</td><td>${t.right} right</td><td>${t.wrong} wrong</td><td>${t.unknown} not known</td><td>${t.proven} proven</td></tr>`).join('')}</tbody></table>
<p class="text">Right: every part of it was played, and nothing was wrong. Wrong: a check did not end as it should. The cause can be the firmware or the check itself; each one is being looked at. Proven: right, and every one of its checks has also shown that it finds a fault put there on purpose.</p>
${analysis.load ? `<h2 id="load">Time to compute the sound</h2>
<p class="text">Measured in the emulator, not on a keyboard, with version <a href="${repo}/commit/${analysis.load.at}">${analysis.load.at}</a>. The sound is made in blocks of 725 millionths of a second (µs). A block that takes longer is heard as a gap.</p>
<table class="stack"><thead><tr><th>What plays</th><th>Longest block</th><th>Part of the time</th></tr></thead><tbody>
${analysis.load.sets.map(([n, a]) => `<tr><th scope="row">${n}</th><td>${a} µs</td><td>${Math.round(a / 7.25)} %</td></tr>`).join('')}</tbody></table>
<p class="text">In these sets no block was late. That is not enough: with more at once, for example every filter open under held chords, a block can take longer than its time. We are working on it. The aim: 30 to 50 % for the heaviest set. ${analysis.heavy > 50 ? 'This aim is not met yet.' : ''} Time from key to sound, in the emulator: at most 5 thousandths of a second for a drum or a bass note, counted from the second contact of the key. Not measured on a keyboard.</p>` : ''}
<h2 id="not-yet">Not there yet</h2>
<ul class="text"><li>GLOBE with low G# or A# held: K1 will set the level of an MC-420's input 1 or input 2.</li><li>SCATTER: the grains of CLOUD moved apart. Its knob is off the panel until it works.</li><li>What is marked "Coming" on the <a href="controls.html">controls page</a>. The panel here has it, but it was not yet played right with the whole firmware.</li><li>Playing together with a real MC-420. In the emulator, only a stand-in has answered for it so far. What was right with it is in the table above.</li><li>Storing is new. Many of the faults below are about it.</li></ul>
<p class="text">Which finished work is in which package, and what of it has run on a keyboard: <a href="install.html#contents">the install page</a>.</p>
<h2 id="faults">Faults our audit found</h2>
<p class="text">In plain words. The exact text is in <a href="${repo}/blob/${commit}/ANALYSIS.md">ANALYSIS.md</a>. "Changed, not yet shown to work" means: the source was corrected, but no test has proved it.</p>
<table class="stack"><thead><tr><th>No.</th><th>Fault</th><th>State</th></tr></thead><tbody>
${analysis.faults.map(f => `<tr><th scope="row">${f.id}</th><td>${PLAIN[f.id] ?? 'Found lately, not yet put in plain words. See ANALYSIS.md.'}</td><td>${stateOf(f.state)}</td></tr>`).join('')}</tbody></table>
<h2 id="new">Latest changes in the instrument</h2>
<table class="stack"><tbody>${changes.map(x => `<tr><th scope="row"><a href="${repo}/commit/${x.id}">${x.date}</a></th><td>${esc(x.text)}</td></tr>`).join('')}</tbody></table>` },

{ path: 'source.html', nav: '', title: 'Source and credits', description: 'Source code, licences and the work this firmware is built on.',
body: `<div class="text"><h1>Source and credits</h1>
<p>The source is on <a href="${repo}">GitHub</a>, under the GNU GPL, version 3 only. Report a fault in its <a href="${repo}/issues">issues</a>. Never attach a backup of your keyboard: it holds an identity of the unit.</p>
<h2>Built on</h2>
<ul><li><strong>Melodee</strong> by Kerem Kilic (Ellic Studio): the platform, from the start of the chip to USB and Bluetooth. GPL-3.0.</li>
<li><strong>Felucca</strong> by Leo Kuroshita (Hügelton Instruments): the hardware layer Melodee is built on.</li>
<li><strong>fm1-emu</strong> by Joakim Eriksson: the emulator our checks run in. MIT.</li>
<li><strong>m-bootloader</strong> and <strong>M-Flasher</strong> by Julius Vitkauskas: the knowledge of start, update and backup. MIT.</li>
<li><strong>Inter Tight</strong>, the typeface of the screen and this site. SIL Open Font License 1.1.</li></ul>
<p>The full list with all notices: <a href="${repo}/blob/main/LICENSING.md">LICENSING.md</a>.</p>
<p>This project has nothing to do with M-VAVE. SMK-37 is the name of their keyboard. Other names belong to their owners.</p>
<h2>The music</h2>
<p>This instrument stands on music that others made first. Dub: King Tubby and Lee "Scratch" Perry, in Kingston, Jamaica. Techno: Juan Atkins, Derrick May and Kevin Saunderson, from Belleville near Detroit.</p>
<h2>This site</h2><p>No cookies, no counting of visitors, nothing loaded from elsewhere. After one visit it works without a connection, except the recordings and the videos.</p></div>` },
  ];
};

export const sheet = ({ facts, valueOf, commit, date, lowOf, late }) => {
  const knob = (p, n) => { const j = facts.pages[p].map[0][n]; return j ? facts.jobs[j] : null; };
  const names = { 1: 'KNOB BANK', 2: 'FADER BANK', 3: 'PATCH', 4: 'PARA', 5: 'FX', 6: 'SEQ', 7: 'ARP', 8: 'NOTE REPEAT', 9: 'SCALE', 10: 'CHORD', 11: 'GLOBE', 13: 'FADER BANK tapped' };
  const cell = j => j ? `<b>${j.name}</b> ${/FILTER$/.test(j.id) ? j.least + '…OPEN…' + j.most : /both ends/.test(valueOf(j)) ? j.most + '…0…' + j.most : valueOf(j)}` : '';
  return `<h1>SMK-420, all controls</h1>
${drawing()}
<table class="map"><thead><tr><th>Hold</th>${[1, 2, 3, 4, 5, 6, 7, 8].map(n => `<th>K${n}</th>`).join('')}</tr></thead><tbody>
${[0, 13, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11].map(p => p === 4 ? `<tr><th scope="row">PARA</th><td colspan="8">each sound has its own eight here, and its own four on the faders; the screen names them</td></tr>` : `<tr><th scope="row">${p ? names[p] : 'nothing'}</th>${[0, 1, 2, 3, 4, 5, 6, 7].map(n => `<td>${cell(knob(p, n))}</td>`).join('')}</tr>`).join('')}
</tbody></table>
<table class="map"><thead><tr><th>Low keys</th>${['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'].map(n => `<th>${n}</th>`).join('')}</tr></thead><tbody>
${[['nothing', facts.drums.map(d => d.toLowerCase())], ...[3, 4, 5, 9, 10, 11].map(p => [names[p], lowOf(p)])].map(([name, list]) => `<tr><th scope="row">${name}</th>${list.map(x => `<td>${x}</td>`).join('')}</tr>`).join('')}
</tbody></table>
<div class="cols"><div><h2>Tap</h2><p><b>PATCH</b> next sound · <b>FX</b> effects clean · <b>KNOB BANK</b> drop · <b>SEQ</b> all loops out, in · <b>FADER BANK</b> knobs are volume effects · <b>PARA</b> knobs on the inside · <b>ARP, NOTE REPEAT, SCALE, CHORD</b> on, off · <b>GLOBE</b> four times: tempo · <b>&lt;</b> undo · <b>&gt;</b> low keys play the KO · <b>OCTAVE</b> upper keys</p><h2>Tap twice</h2><p><b>ARP, NOTE REPEAT</b> stays on when you let go, one tap ends it · <b>SCALE</b> next scale</p></div>
<div><h2>Pads</h2><p><b>empty</b> record · <b>red</b> close the loop · <b>green</b> mute · <b>yellow</b> play · <b>held ${facts.eraseMs / 1000} s</b> erase · with <b>&lt;</b> this pad's last change · with <b>SEQ</b> empty: keep what you played, full: pick · with <b>FADER BANK</b> pick, for the knobs and levels · with <b>PATCH</b> choose a sound: 1–4 BASS, 5–8 LEAD, 9–12 STAB, 13–16 PAD</p><h2>Clear</h2><p>Hold <b>GLOBE</b>, press the highest key: all loops gone. <b>&lt;</b> brings them back.</p></div>
<div><h2>Faders</h2><p><b>1</b> keys · <b>2</b> loops · <b>3</b> drums · <b>4</b> length. With <b>PARA</b>: four of the sound's own, most often attack, decay, sustain, release. With <b>FADER BANK</b>: levels of four loops. With <b>GLOBE</b>: 4 is the output.</p>
<h2>Store</h2><p>Stop the loops. Hold both <b>OCTAVE</b> 1 s: K1 what, K8 place, <b>OCTAVE +</b> stores, <b>OCTAVE −</b> leaves. Load: hold <b>GLOBE</b>, K8 place, low A.</p>
<h2>When it hangs</h2><p>Hold <b>&lt;</b>, press <b>SEQ PLAY</b>: all notes off.</p></div></div>
<p class="foot">In grey: not there yet. ${late ? `${late} ${late === 1 ? 'sentence' : 'sentences'} of the controls page still ${late === 1 ? 'has' : 'have'} the mark "Coming". ` : ''}Unproven: read the install page first. Source ${commit.slice(0, 7)}, ${date}. anentrypoint.github.io/SMK-420</p>`;
};
