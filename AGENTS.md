# Source attribution

- New Melodee code is credited to `Kerem Kilic (Ellic Studio)`; do not copy Leo Kuroshita's copyright header into independently written files.
- Preserve the applicable SPDX licence identifier and all actual third-party notices.
- For mixed files, credit Melodee's work and identify retained Felucca code with `Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments`.
- Check source history and provenance when moving, extracting, porting or replacing code. A shared licence, include, protocol, or generic boilerplate does not establish authorship.
- Keep original notices on unchanged upstream code. Do not remove attribution merely because a derived file has extensive modifications.

# UI status placement

- Follow `docs/design/README.md` → “Status indicators” for new or changed indicators.
- Ongoing state belongs in the shared header and follows the state lifetime; reserve toasts for brief explanations and dialogs for decisions.

# Releases

- Release firmware must be built and attested by `zvenson/fm1-build/.github/workflows/build.yml@v1`, following its [README](https://github.com/zvenson/fm1-build#readme). Use a new reviewed version tag when upgrading the shared workflow.
- Keep host/web tests blocking, verify the firmware attestations, and publish the draft only after the complete recovery set and checksums pass validation. Do not substitute a local build for the attested packages.
- Follow [BUILDING.md → Releases](BUILDING.md#releases) for the release process and verification command.

# Machines in Actions

- About twenty machines serve all repositories, first come, first served, and GitHub knows no priority. So the short and the many must leave room: `try` runs two at a time, `patch bench` three, an audit two machines. The rest wait in their own line and none is thrown out of it (`queue: max`).
- Order: a package or the whole list of cases for one, then checks on a push, then trials, then audits. While a whole list or a package waits for machines, start no trial and no audit.
- A new run never stops an older one that runs or stands next in line (`cancel-in-progress: false`). A second one waits, and only a still newer one takes that second place. A run that a newer commit covers is cancelled by the one who started it, not by the workflow.
- A push starts what takes a few minutes. What takes longer runs at night by its timetable or is started by hand: whole audits, planted faults with `--plant all`, long random play.
- The account is shared by every agent and GitHub limits its calls: at most one watcher for a run, checking every ten minutes or slower (longer while it is queued), no `gh run watch` at its 3 s default, no log fetching in loops.
- Before starting a run by hand: `gh run list --status queued`. One run for one question; all parts of a workflow in one start instead of one start for each part.

# Website installer

- The owner asked for the installer on the public site although no auditor has signed a build. `site/content/install.mjs`, `restore.mjs` and `rescue.mjs` must keep saying what is and is not proven; change a claim only with its evidence.
- `site/packages/` keeps the only lasting copy of the offered CI packages (Actions artifacts expire). Add a package only as the unchanged file of a named run, with its SHA-256 in `packages.json`; the site build and check refuse any other bytes. They are not releases and carry no attestation.
- `site/look/install.js` waits 25 s for the first request of an install, not the library's 8 s: SMK-420 asks UPDATE? and takes the yes for up to 15 s.
- A rehearsal result of the stock restore goes into `site/content/restore.mjs`. The first package in `packages.json` is the one the step-by-step instructions name, so it must be one that has run on a keyboard.
- M-VAVE's V016 file is linked from the maker's own server and checked by SHA-256 in the browser; it is never copied into the repository, the site or a release. Their server sends no CORS header, so the page cannot fetch it itself.

# Website films

- The films of `videos.html` are on the branch `films`, not on `main`, so that no other job has to fetch them. The site build checks that branch out and stops if a file is missing. Never delete or merge the branch.
- `site/content/films.json` lists the films in their order. A new film needs its `.mp4`, `.vtt` and `.webp` on the branch and a line there.
