#!/usr/bin/env bash
# Starts a release: sets the version, commits and tags it. Pushing it makes
# GitHub build the packages and publish the release (a push to main with a
# version that has no release yet does that too, tag or not).
#   tools/release.sh 1.1.0
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

version="${1:-}"
if ! [[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Usage: tools/release.sh <version>, like 1.1.0" >&2
    exit 1
fi
current=$(sed -n 's/^project(Headroom VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
if git rev-parse -q --verify "refs/tags/v$version" >/dev/null; then
    echo "Tag v$version already exists." >&2
    exit 1
fi
if ! git diff --quiet || ! git diff --cached --quiet; then
    echo "Commit or stash your changes first." >&2
    exit 1
fi
publish() {
    echo "Publish it with:"
    echo "    git push origin $(git branch --show-current) v$version"
}

# The version that's already set, never released yet (the first release): just tag it
if [ "$current" = "$version" ]; then
    if ! grep -q "<release version=\"$version\"" io.github.detsibli.Headroom.metainfo.xml; then
        echo "io.github.detsibli.Headroom.metainfo.xml has no <release> for $version." >&2
        exit 1
    fi
    git tag -a "v$version" -m "Headroom $version"
    echo "Version $version is tagged v$version."
    publish
    exit 0
fi
if [ "$(printf '%s\n%s\n' "$current" "$version" | sort -V | tail -n1)" != "$version" ]; then
    echo "The version is $current now; the new one has to be higher." >&2
    exit 1
fi

sed -i "s/^project(Headroom VERSION [0-9.]*/project(Headroom VERSION $version/" CMakeLists.txt
sed -i -e "s/^pkgver=.*/pkgver=$version/" -e "s/^pkgrel=.*/pkgrel=1/" packaging/arch/PKGBUILD
# Software centers list releases from the AppStream file
sed -i "s|^  <releases>|  <releases>\n    <release version=\"$version\" date=\"$(date +%F)\"/>|" io.github.detsibli.Headroom.metainfo.xml
git add CMakeLists.txt packaging/arch/PKGBUILD io.github.detsibli.Headroom.metainfo.xml
git commit -q -m "Release $version"
git tag -a "v$version" -m "Headroom $version"

echo "Version $version is committed and tagged v$version."
publish
