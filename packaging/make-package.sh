#!/bin/sh
# Run on Haiku from anywhere: builds from clean and writes the .hpkg into the
# directory given, or the current one.
set -e
out=$(cd "${1:-.}" && pwd)
cd "$(dirname "$0")/.."
rm -rf objects.*
make

stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
mkdir -p "$stage/apps" "$stage/data/deskbar/menu/Applications" \
	"$stage/documentation/packages/pantry"
cp -a objects.*/Pantry "$stage/apps/"
# strip drops the resources (icon, version), so they go back in afterwards
strip "$stage/apps/Pantry"
xres -o "$stage/apps/Pantry" objects.*/Pantry.rsrc
mimeset -f "$stage/apps/Pantry"
ln -s ../../../../apps/Pantry "$stage/data/deskbar/menu/Applications/Pantry"
cp README.md LICENSE docs/user-guide.md docs/index.html docs/release-notes.md "$stage/documentation/packages/pantry/"
cp packaging/PackageInfo "$stage/.PackageInfo"

version=$(awk '$1 == "version" { print $2; exit }' packaging/PackageInfo)
package create -C "$stage" "$out/pantry-$version-x86_64.hpkg"
