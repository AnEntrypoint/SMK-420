#!/usr/bin/env bash
set -euo pipefail
commit=$1
own=$(mktemp -d)
[[ $commit =~ ^[0-9a-f]{40}$ ]] || { echo "the candidate is a full commit, not: $commit"; exit 1; }
git merge-base --is-ancestor "$commit" origin/main || { echo "$commit is not on main"; exit 1; }
echo "judged by $(git rev-parse HEAD)"
cp -r instrument/audit/flash "$own/"
git checkout -q --detach "$commit"
rm -rf instrument/audit/flash
mkdir -p instrument/audit
cp -r "$own/flash" instrument/audit/
echo "candidate $(git rev-parse HEAD)"
