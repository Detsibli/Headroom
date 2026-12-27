#!/usr/bin/env bash
# Every script git tracks (a file starting with #!) must be executable in git.
# Checkouts on drives without file modes (NTFS, exFAT) lose the bit silently,
# and GitHub then can't run them. Fix one with: git update-index --chmod=+x <file>
set -euo pipefail
cd "$1"
if ! git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    echo "Not a git checkout: nothing to check"
    exit 0
fi
bad=0
while read -r mode _ _ file; do
    [ "$mode" = 120000 ] && continue
    if [ "$(head -c2 -- "$file" 2>/dev/null)" = '#!' ] && [ "$mode" != 100755 ]; then
        echo "Not executable in git: $file"
        bad=1
    fi
done < <(git ls-files -s)
exit $bad
