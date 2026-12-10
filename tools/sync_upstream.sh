#!/usr/bin/env bash
# Brings Marcos' latest (https://github.com/zxmarcos/waveod) into this fork.
#
#   tools/sync_upstream.sh           fetch, merge and push to fork/main
#   tools/sync_upstream.sh --check   only say whether there is something new
#
# The merge is a normal one (never --ours/--theirs): where Marcos changed the same lines as the fork
# (Android app, wvlib, elfgen, the fork's docs) git stops and the files are yours to resolve. After
# resolving: git add <files> && git commit, then run the script again to push.
set -euo pipefail
cd "$(dirname "$0")/.."

check=0
[ "${1:-}" = "--check" ] && check=1

git fetch origin --tags
git fetch fork

if git merge-base --is-ancestor origin/main main; then
    echo "Marcos' main is already in main."
    # a merge resolved by hand (the script stopped on conflicts) still has to go to fork/main
    if ! git merge-base --is-ancestor main fork/main; then
        git push fork main
        echo "Done: fork/main now has main's $(git rev-parse --short main)."
    fi
    exit 0
fi

echo "New from Marcos (origin/main -> main):"
git log --oneline main..origin/main | sed 's/^/  /'
[ "$check" = 1 ] && exit 0

if ! git merge --no-ff origin/main -m "Merge origin/main (Marcos) into the fork"; then
    echo
    echo "Conflito. Resolva os arquivos acima (o fork tem trabalho próprio neles), depois:"
    echo "  git add <arquivos> && git commit"
    echo "  tools/sync_upstream.sh"
    exit 1
fi

git push fork main
echo "Done: fork/main now has Marcos' $(git rev-parse --short origin/main)."
