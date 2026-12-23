# Design log of the SMK-420 site

## Traversal Plan
Brief in one sentence: the manual of a firmware that cannot be installed yet, for people who play loops live, without any marketing.
Mode: Adaptive, because the readers must find a control in seconds. Run type: Full. Cost setting: full panel of eight seats in four rounds of three or fewer; bounded, see the Compliance Check.
Seed: First Things First Manifesto (Ken Garland); Ten Principles of Good Design (Dieter Rams); WCAG 2.2 Contrast and Perceivability (W3C); The Medium Is the Massage (Marshall McLuhan, Quentin Fiore). Counterpoint by a dotted edge: The End of Print (David Carson, Lewis Blackwell), declined.
Tools: pick_panel.py for the seats, one agent for each seat, frontier.py for the graph, playwriter for looking, site/visit.mjs for measuring, no graph renderer.
Written after the moves were made, not before. That is a break of the method and is said here.

## Decision Records
## Move M1: The firmware is the main picture (BREAK)
Depends on: none. Anchor: The Medium Is the Massage (Marshall McLuhan, Quentin Fiore)
Intent: The first screen is the instrument itself: the drawn panel, run by the firmware's own C code, in place of a picture of it.
Alternatives rejected: A photo with callouts (says nothing true about this firmware); a video (heavy, cannot be asked).
Cost: 325 to 370 KB of code, and the page must say that it is not the chip.
Fence: WCAG 2.2 Contrast and Perceivability (W3C): a page must work without sight, sound or mouse; so every control has a name, a value and a text.

## Move M2: Tasks first (KEEP-THE-RULE)
Depends on: M1. Anchor: Ten Principles of Good Design (Dieter Rams)
Intent: Four tasks stand above the panel; three play themselves, one is a link.
Alternatives rejected: A menu of features; a long introduction.
Cost: The first screen on a phone shows only the top of the panel.
Fence: none broken

## Move M3: What is missing is said in words (KEEP-THE-RULE)
Depends on: M1. Anchor: First Things First Manifesto (Ken Garland)
Intent: "Nothing to install yet" stands in the second line; every missing part carries "Not there yet."
Alternatives rejected: A small badge; leaving the parts out.
Cost: The page looks less finished than its neighbours.
Fence: none broken

## Move M4: A held button renames the panel, also without sound (BREAK)
Depends on: M1. Anchor: The Medium Is the Massage (Marshall McLuhan, Quentin Fiore)
Intent: Touch FX and the eight knobs, the twelve low keys and the screen show what they become. This pushes M1 further (S4).
Alternatives rejected: A table for each button (stays below, for reading); names only after switching on.
Cost: Twelve more pictures of the screen, 50 KB, loaded when touched.
Fence: A label should not move: here the instrument itself changes its labels.

## Move M5: Words beside colours (KEEP-THE-RULE)
Depends on: M1, M4. Anchor: WCAG 2.2 Contrast and Perceivability (W3C)
Intent: Pads say plays, records, muted, next. Focus, held and chosen have three different forms.
Alternatives rejected: Icons on the pads.
Cost: Small type on the pads, 11 pixels.
Fence: none broken

## Move M6: Steps before the panel (KEEP-THE-RULE)
Depends on: M2. Anchor: Ten Principles of Good Design (Dieter Rams)
Intent: On the play page the first steps come before the panel, "Show me" stands in one column, a Stop button beside the text.
Alternatives rejected: Panel fixed at the top (covers the steps on a phone).
Cost: The panel is one screen further down.
Fence: none broken

## Panel Reports
Seats and verdicts: R0 Krug OBJECT, Cairo OBJECT, Mace OBJECT. R1 Holmes OBJECT, Debord OBJECT, Shklovsky OBJECT. R2 Arnheim PASS, Miller OBJECT. R3 Krug PASS, Cairo OBJECT, Mace OBJECT, Holmes OBJECT, Debord OBJECT, Shklovsky PASS. The objections of R3 were answered and measured by site/visit.mjs, not judged again.

#### Resolutions, round R0
| Finding | Resolution |
|---|---|
| Krug: "Back to V016" promises a way back | ADAPT (M3): named "Backup, V016" |
| Krug: links and players look alike | ADAPT (M2): buttons with a play mark |
| Krug: menu cut off on the phone | ADAPT (M2): two lines, all seven names |
| Cairo: load printed without its version | ADAPT (M3): version named beside the figure |
| Cairo: filter range reads as one scale | ADAPT (M3): two directions and the middle |
| Cairo: start values missing | ADAPT (M3): printed; wrong at first, see R3 |
| Mace: focus ring broken on the keys | ADAPT (M5): drawn inside the key |
| Mace: forced colours lose choice and pointers | ADAPT (M5) |
| Mace: small buttons too close between 900 and 1240 px | ADAPT (M5): other layout below 1040 px, taller above |

#### Resolutions, round R1
| Finding | Resolution |
|---|---|
| Holmes: pads speak in colours only | ADAPT (M5) |
| Holmes: 86 stops before the first instruction | ADAPT (M6): "Skip the panel" |
| Debord: "Not there yet" marks are empty and invisible | ADAPT (M3): real words, and a check in the browser |
| Debord: "Everything on the panel works" | ADAPT (M3): sentence removed |
| Shklovsky: the renaming is buried | ADAPT (M4) |
| Shklovsky: resting knobs all at zero | ADAPT (M4): values from the firmware |

#### Resolutions, round R2
| Finding | Resolution |
|---|---|
| Arnheim: RESONANCE runs into DRIVE on the phone | ADAPT (M5) |
| Miller: the music has no sources | ADAPT (M3): "The music" on the credits page, applied, not judged again |

#### Resolutions, round R3
| Finding | Resolution |
|---|---|
| Krug: a player reading the steps meets "Switch on" late | OVERRULE: the steps are for the keyboard; "Show me" switches the panel on by itself |
| Cairo: start values differ from the panel | ADAPT (M4): read from the firmware at switch-on |
| Cairo: SCATTER brings in CLOUD; CLOUD leaves out the bass | ADAPT (M3) |
| Mace: focus lost on a control in use | ADAPT (M5): checked with real keys in every build |
| Mace: the dark red pad has no word | ADAPT (M5): "next" |
| Holmes: how to hold a button is not said on the play page | ADAPT (M6) |
| Holmes: pad words 9 px | ADAPT (M5): 11 px |
| Holmes: lit buttons tell a screen reader nothing | ADAPT (M5): "SEQ PLAY, lit" |
| Holmes: a click alone does nothing | ADAPT (M5): checked in every build |
| Debord: the recordings do not work without a connection | ADAPT (M3): said on both pages |
| Debord: "1/8." reads as a full stop | ADAPT (M3): "1/8 dotted" |

## Frontier
| Candidate | Status |
|---|---|
| `mcluhan` | TAKEN (M1) |
| `rams` | TAKEN (M2) |
| `fft` | TAKEN (M3) |
| `wcag` | TAKEN (M5) |
| `c_refactor` deletion | TAKEN (M6): the slogan-like end sentence and the panel above the steps went |
| `carson` | DEFERRED: declined, broken legibility harms a reader at a keyboard; revisit when a poster or record sleeve is asked for |
| `albers` | DEFERRED: colour comes from the firmware's own lights; revisit when the firmware changes them |
| `bantjes` | DEFERRED: ornament declined by the brief; revisit when the owner asks |
| `sagmB` | DEFERRED: revisit after the first owner has used the page |
| `pater` | DEFERRED: nothing is sold here; revisit when that changes |
| `barnbrook` | DEFERRED: no change to the page; revisit after the next full run |
| `brody` | DEFERRED: no change to the page; revisit after the next full run |
| `glaser` | DEFERRED: no change to the page; revisit after the next full run |
| `lookC` | DEFERRED: no change to the page; revisit after the next full run |
| `c_kiss` | DEFERRED: same direction as M2; revisit after the install page is written |
| `c_occam` | DEFERRED: same direction as M2; revisit after the install page is written |
| `mies` | DEFERRED: same direction as M2; revisit after the install page is written |
| `sullivan` | DEFERRED: same direction as M2; revisit after the install page is written |
| `c_qas` | DEFERRED: a time limit for a person; resume when an owner tries the four tasks |
| `horton` | DEFERRED: resume when a screen reader and a real phone have been tried |
| `kalbag` | DEFERRED: resume when a screen reader and a real phone have been tried |
| `mace` | DEFERRED: resume when a screen reader and a real phone have been tried |
| `crit_soc_garland` | DEFERRED: not seated; next run |
| `crit_inc_holmes` | DEFERRED: seated as critics in the rounds; seat them again after the install page |
| `crit_inc_mace` | DEFERRED: seated as critics in the rounds; seat them again after the install page |
| `emigre` | DEFERRED: declined with the counterpoint; revisit when a poster is asked for |
| `weingart` | DEFERRED: declined with the counterpoint; revisit when a poster is asked for |
| `c_curse` | DEFERRED: resume when a first owner has tried the page |
| `maya` | DEFERRED: revisit after the install page |

## Anchor Ledger
| Anchor | Role | Status | Evidence | Note |
|---|---|---|---|---|
| The Medium Is the Massage (Marshall McLuhan, Quentin Fiore) | Breaker | KEEP | M1, M4 | survived Shklovsky: buried until M4 |
| Ten Principles of Good Design (Dieter Rams) | Rule | KEEP | M2, M6 | survived Krug: links and players alike |
| WCAG 2.2 Contrast and Perceivability (W3C) | Rule | ADAPT | M5 | Mace and Holmes found eight faults |
| First Things First Manifesto (Ken Garland) | Stance | KEEP | M3 | survived Debord: the confession was invisible |
| The End of Print (David Carson, Lewis Blackwell) | Counterpoint | SCRAP | Frontier | declined with reason |

## Compliance Check
- Anchor quota, seats from the picker, evidence file for each round: done.
- Measured by site/visit.mjs in every build: sideways scroll at six widths, touch targets, cut names, visible marks, focus with real keys, sound demos, offline files.
- Not done: records before the moves; two quiet WHOLE rounds (S3); a second look by Arnheim and Miller; Shadw and Vercel files and og:image, because this site lives on GitHub Pages only; import into the seat ledger.
- Not known: a real phone, a screen reader, Safari and Firefox, a person against the clock.

## Graph amendments
A manual needs a witness who holds the source. Most true faults came from the seat that compared sentences with code; the graph has no anchor for a sentence that is checked by a build.

## Carry-Forward Ledger
- An empty span with only `content` shows nothing; `content` needs a pseudo element. Ten marks were 0 px wide.
- A minimum height together with an aspect ratio widens a block: the panel overflowed at 1060 px.
- A service worker that serves from its store first shows a returning visitor the old site; the new worker must renew the page.
- A generic start value in a table is not the value at switch-on when a sound overrides it.
