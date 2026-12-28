# SMK-37 instrument

[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)

Private firmware for the M-VAVE SMK-37 Elite: 16 loops, bass, lead, stab, pad and 12 drums, played alone, with a KO, with the MC-420, or all three.

Not finished, and no independent auditor has signed a build. One build, 69b0144, has been flashed to one keyboard, came up as SMK-420 USB audio and MIDI, sounded a note and was used to make a few casual tracks; no single feature was separately verified there. The way back to V016 is not proven. Read the [install page](https://anentrypoint.github.io/SMK-420/install.html) before you flash. Rules and layout: [instrument/AGENTS.md](instrument/AGENTS.md). State: [instrument/HANDOVER.md](instrument/HANDOVER.md).

**Do not let another installer update it.** The keyboard answers the update handshake as `SMK-37 Elite_92000`. Melodee's web installer reads that as Melodee 2.0.0 and offers
an update, which replaces SMK-420 with Melodee and clears its stored sets; the page's backup cannot read them. Refuse it, and give `tools/fm1_install.py` only packages
built here or the maker's own. The name stays because it carries the keyboard's model, which the maker's updater (the way back to V016) and `tools/fm1_install.py` go by.

The platform is [Melodee](https://github.com/keremimo/melodee) nightly `de21c59`, Copyright (C) 2026 Kerem Kilic (Ellic Studio), with portions
Copyright (C) 2026 Leo Kuroshita (Hügelton Instruments), GPL-3.0-only, changed here from 2026-12-23 on by lanmower. Its licences and notices:
[LICENSING.md](LICENSING.md). The documents in `docs`, `BUILDING.md` and `SMK37.md` are Melodee's and describe the platform, not this instrument.
