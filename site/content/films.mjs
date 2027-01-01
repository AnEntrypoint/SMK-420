import { readFileSync } from 'node:fs';

export const FILMS = JSON.parse(readFileSync(new URL('films.json', import.meta.url), 'utf8'));
export const fileNames = [...FILMS.quick, ...FILMS.deep].flatMap(f => ['mp4', 'vtt', 'webp'].map(end => f.file + '.' + end));

const time = s => Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0');
const minutes = list => Math.round(list.reduce((sum, f) => sum + f.seconds, 0) / 60);
const list = (films, esc) => `<ol class="films">${films.map((f, i) => `<li class="film"><h3 id="${f.file}">${i + 1}. ${esc(f.title)}</h3><p>${esc(f.says)} <span>${time(f.seconds)}${f.again ? ', filmed ' + FILMS.again.date : ''}</span></p><video controls preload="none" width="1920" height="1080" poster="films/${f.file}.webp" src="films/${f.file}.mp4" aria-label="${esc(f.title)}"><track kind="captions" srclang="en" label="English" src="films/${f.file}.vtt"></video></li>`).join('\n')}</ol>`;

export const filmsPage = ({ esc, repo }) => `<h1>Videos</h1>
<p class="text lead">${FILMS.quick.length} short lessons to start with, then ${FILMS.deep.length} that go through every button, knob and key. <a href="#deep">To the long ones</a></p>
<p class="text soft">Filmed with this firmware's own code on a computer, not on a keyboard, in the version of ${FILMS.filmed.date} (<a href="${repo}/commit/${FILMS.filmed.commit}">${FILMS.filmed.commit}</a> and a little before). The ones that say so were filmed again on ${FILMS.again.date} (<a href="${repo}/commit/${FILMS.again.commit}">${FILMS.again.commit}</a>), since the instrument had changed there. A newer build can look or sound a little different. Where a film and the <a href="controls.html">controls page</a> do not agree, the controls page is right. The words are in the picture too. The films need a connection.</p>
<h2 id="quick">Quick start, ${minutes(FILMS.quick)} minutes</h2>
${list(FILMS.quick, esc)}
<h2 id="deep">In depth, ${minutes(FILMS.deep)} minutes</h2>
${list(FILMS.deep, esc)}`;
