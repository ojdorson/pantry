#!/bin/bash
# Runs on Haiku. For files CD Masher wrote, what Pantry would propose from the release the
# files name must not disagree with what they hold (curly against plain quotes aside).
# Reads only; asks MusicBrainz about one second per request.
# usage: compare-cdmasher.sh <music folder> ...
export LC_ALL=en_US.UTF-8
T=${T:-$HOME/Development/src/pantry/tests/objects.x86_64-cc15-release/pantry-test}
status=0
for folder in "$@"; do
	echo "== $folder"
	$T compare "$folder" || status=1
done
exit $status
