const FIRST = ['rest-empty-S.png', 'rest-loops-S.png', 'rest-empty-K.png', 'rest-empty-M.png', 'rest-sixteen-loops-S.png', 'mc-rest-M.png'];

export const prominent = list => FIRST.map(file => list.find(s => s.file === file) ?? (() => { throw new Error('site/screens: no picture ' + file); })());

const BUILD = / \(screen build, drawn by the screen's own code on a host\)$/, PLAYED = / \(([^()]*); real firmware in the emulator\)$/;

const esc = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

export const shots = captions => captions.split('\n').filter(Boolean).map(line => {
  const [file, said] = line.split('\t'), played = said?.match(PLAYED), built = BUILD.test(said ?? '');
  if (!played && !built) throw new Error('site/screens/captions.txt: no source named for ' + file);
  return { file, says: said.replace(PLAYED, '').replace(BUILD, ''), setup: played?.[1], played: Boolean(played) };
});

const figure = s => `<figure><img src="screens/${s.file}" width="240" height="${s.played ? 340 : 240}" loading="lazy" alt="${esc(s.says)}"><figcaption>${esc(s.says)} <span class="soft">${s.played ? 'Firmware in the emulator, ' + esc(s.setup) + '.' : 'Screen code alone on a build computer.'}</span></figcaption></figure>`;

export const gallery = list => `<div class="shots">${list.map(figure).join('\n')}</div>`;

const PICTURED = 'ae52eba';

export const newScreen = ({ tested, newest }) => `<p>${newest === PICTURED ? `This is the screen of the newest package, ${newest}, and the pictures were taken from it.` : `The pictures were taken from build ${PICTURED}; the newest package, ${newest}, may draw some screens differently.`} <strong>It has never been on a keyboard.</strong> The build that runs on one keyboard, ${tested}, draws an older screen.</p>`;

export const screensPage = ({ list, tested, newest, repo }) => {
  const first = prominent(list), rest = list.filter(s => !first.includes(s));
  return `<h1>Screens</h1>
<div class="text">${newScreen({ tested, newest })}
<p>Two kinds of picture. <strong>Firmware in the emulator</strong>: the whole firmware of build ${PICTURED} ran in an emulator, and this is what its display showed; the squares under the screen are the pad lights. <strong>Screen code alone</strong>: the program that draws the screen was run by itself on a build computer, with made-up states. Neither is a photograph of a keyboard. The pictures come from <a href="${repo}/actions/runs/52733058113">run 52733058113</a>.</p></div>
<h2 id="rest">At switch-on and at rest</h2>
${gallery(first)}
<h2 id="played">From the firmware in the emulator</h2>
${gallery(rest.filter(s => s.played))}
<h2 id="drawn">From the screen code alone</h2>
${gallery(rest.filter(s => !s.played))}`;
};
