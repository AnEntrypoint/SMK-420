#!/bin/sh
set -eu
if [ "$EVENT" != schedule ]; then echo go=true; exit; fi
last=$(git log -1 --format=%H -- site ANALYSIS.md .github/workflows/site.yml ':(glob)instrument/screen/*.h' ':(glob)instrument/controls/*.h' instrument/sound/kits.h instrument/sound/sounds.h instrument/sound/passed.h instrument/cases/rows.txt)
echo "last change for the site: $last" >&2
heads=$(gh api "repos/$GITHUB_REPOSITORY/actions/workflows/site.yml/runs?branch=main&per_page=50" --jq ".workflow_runs[] | select(.id != $GITHUB_RUN_ID and .event != \"workflow_run\" and (.conclusion == \"success\" or .conclusion == \"failure\" or .conclusion == null)) | .head_sha")
for head in $heads; do
  if git merge-base --is-ancestor "$last" "$head" 2>/dev/null; then echo "already handled at $head" >&2; echo go=false; exit; fi
done
echo go=true
