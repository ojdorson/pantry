#!/bin/bash
# Runs on Haiku. Builds a throwaway BFS volume, makes files in every format, and checks the
# core against ffmpeg as an independent judge of the audio.
export LC_ALL=en_US.UTF-8
mkdir -p $HOME/Development/pantry-test
T=${T:-$HOME/Development/src/pantry/tests/objects.x86_64-cc15-release/pantry-test}
export PANTRY_SETTINGS=$HOME/Development/pantry-test/settings
export MEDIAMISE_SETTINGS=$HOME/Development/pantry-test/suite
mkdir -p "$MEDIAMISE_SETTINGS" && : > "$MEDIAMISE_SETTINGS/use-genre-list"
IMG=$HOME/Development/pantry-test/pantry-test.img
VOL=pantrytest
MNT=/$VOL
pass=0; fail=0
ok() { pass=$((pass+1)); }
bad() { fail=$((fail+1)); echo "FAIL: $*"; }
check() { if eval "$2"; then ok; else bad "$1"; fi; }

cleanup() {
	unmount $MNT 2>/dev/null
	[ -n "$DEV" ] && diskimage unregister $DEV >/dev/null 2>&1
	rm -f $IMG
	rmdir $MNT 2>/dev/null
	rm -rf $PANTRY_SETTINGS
}

# an earlier run's mount point stays behind as a plain folder that refuses new files
[ -d $MNT ] && { unmount $MNT 2>/dev/null; rm -rf $MNT/* 2>/dev/null; rmdir $MNT 2>/dev/null; }

rm -f $IMG; 
dd if=/dev/zero of=$IMG bs=1M count=256 2>/dev/null
DEV=$(diskimage register $IMG | grep -o '/dev/[^" ]*' | head -1)
mkfs -q -t bfs $DEV $VOL >/dev/null 2>&1
mountvolume $VOL >/dev/null 2>&1
for i in 1 2 3 4 5 6 7 8 9 10; do [ -d $MNT ] && break; sleep 1; done
[ -d $MNT ] || { echo "no volume"; cleanup; exit 1; }
trap cleanup EXIT

md5a() { ffmpeg -nostdin -v error -i "$1" -map 0:a -c copy -f md5 - 2>&1; }
mk() { # file frequency extra-args
	ffmpeg -nostdin -v error -y -f lavfi -i "sine=frequency=$2:duration=3" -metadata title="Song $2" \
		-metadata artist="Test Artist" -metadata album="Test Album" -metadata track=$3 "${@:4}" "$1"
}

A=$MNT/Artist/Album
mkdir -p "$A"
mk "$A/01 one.mp3" 300 1 -c:a libmp3lame
mk "$A/02 two.flac" 400 2 -c:a flac
mk "$A/03 three.m4a" 500 3 -c:a alac
mk "$A/04 four.m4a" 600 4 -c:a aac
mk "$A/05 five.ogg" 700 5 -c:a libvorbis
mk "$A/06 six.opus" 800 6 -c:a libopus
mk "$A/07 seven.wav" 900 7 -c:a pcm_s16le -write_id3v2 1
mk "$A/08 eight.aiff" 1000 8 -c:a pcm_s16be -write_id3v2 1

echo "== read"
for f in "$A"/*; do
	out=$($T read "$f")
	check "read $f" 'echo "$out" | grep -q "Title=Song" || echo "$out" | grep -qi "title="'
	check "read artist $f" 'echo "$out" | grep -q "Test Artist"'
done

echo "== write tags and attributes, audio unchanged"
for f in "$A"/*; do
	before=$(md5a "$f")
	r=$($T write "$f" both Title="New Ünïcode Title" Artist="Björk" Album="Réunion" Track=3 Disc=1 Year=1999 Genre=Pop)
	check "write $f: $r" 'echo "$r" | grep -q "write: No error\|write: Success\|write: B_OK\|write: No Error"'
	after=$(md5a "$f")
	check "audio unchanged $f" '[ "$before" = "$after" ]'
	out=$($T read "$f")
	check "tag roundtrip $f" 'echo "$out" | grep -A20 "^tags:" | grep -q "Björk"'
	check "attr roundtrip $f" 'echo "$out" | grep -A30 "^attributes:" | grep -q "Björk"'
	check "status $f" 'echo "$out" | grep -q "status=Test confidence=90"'
	check "ffmpeg sees title $f" 'ffprobe -v error -show_entries format_tags:stream_tags "$f" 2>&1 | grep -qi "title=New"'
done
check "twin attribute" 'catattr Media:Title "$A/01 one.mp3" | grep -q "New"; catattr Audio:Title "$A/01 one.mp3" | grep -q "New"'
check "track int32" 'catattr Audio:Track "$A/01 one.mp3" | grep -q "int32\|3"'

echo "== hidden track 0"
for f in "$A"/*; do
	cp "$f" $HOME/Development/pantry-test/zero.${f##*.}
	$T write $HOME/Development/pantry-test/zero.${f##*.} both Track=0 >/dev/null
	check "track 0 kept $f" '$T read $HOME/Development/pantry-test/zero.${f##*.} | grep -A30 "^tags:" | grep -q "Track=0"'
	rm -f $HOME/Development/pantry-test/zero.${f##*.}
done

echo "== replaygain"
R=$HOME/Development/pantry-test/rgtest
rm -rf $R; mkdir -p $R
for f in "$A"/*; do cp "$f" "$R/"; done
before=$(for f in $R/*; do md5a "$f"; done)
r=$($T replaygain $R/*)
check "replaygain run: $r" 'echo "$r" | grep -q "replaygain: No error"'
for f in $R/*; do
	check "replaygain tags $f" '$T read "$f" | grep -q "replaygain=1"'
done
check "replaygain audio unchanged" '[ "$before" = "$(for f in $R/*; do md5a "$f"; done)" ]'
rm -rf $R

echo "== cover art"
R=$HOME/Development/pantry-test/covertest
rm -rf $R; mkdir -p $R
ffmpeg -nostdin -v error -y -f lavfi -i color=c=red:s=200x200 -frames:v 1 $R/c.jpg
for f in "$A"/*; do
	cp "$f" "$R/"
	b=$R/$(basename "$f")
	before=$(md5a "$b")
	r=$($T cover $R/c.jpg "$b")
	check "cover $f: $r" 'echo "$r" | grep -q "cover: No error"'
	check "cover present $f" '$T read "$b" | grep -q "cover=1"'
	check "cover audio unchanged $f" '[ "$before" = "$(md5a "$b")" ]'
done
rm -rf $R

echo "== same album in two formats"
G=$MNT/Groups
mkdir -p "$G/Music/Band/Rec" "$G/Music/Band/Rec Deluxe" "$G/Music (FLAC)/Band/Rec"
for n in 1 2 3; do
	mk "$G/Music/Band/Rec/0$n a.mp3" 300 $n -c:a libmp3lame -metadata album="Rec's" -metadata artist=Band
	mk "$G/Music (FLAC)/Band/Rec/0$n a.flac" 300 $n -c:a flac -metadata album="Rec’s" -metadata artist=Band
done
mk "$G/Music/Band/Rec Deluxe/01 a.mp3" 300 1 -c:a libmp3lame -metadata album="Rec's" -metadata artist=Band
out=$($T groups "$G")
check "two formats make one album" 'echo "$out" | grep -c "^album" | grep -q "^2$"'
check "copy tracks matched" 'echo "$out" | grep -q "1 copies" && echo "$out" | grep -q "unmatched=0"'
rm -rf "$G"

echo "== no staging left"
check "no staging dir content" '[ -z "$(ls -A $MNT/.pantry-staging 2>/dev/null)" ]'

echo "== undo"
for f in "$A"/*; do
	r=$($T undo "$f")
	out=$($T read "$f")
	check "undo $f: $r" 'echo "$out" | grep -A20 "^tags:" | grep -q "Song"'
done

echo "== fault injection"
for n in 1 2 3 4 5 6; do
	f="$A/01 one.mp3"
	cp "$f" $HOME/Development/pantry-test/orig.bin
	h0=$(md5a "$f")
	PANTRY_FAULT=$n $T write "$f" both Title="Fault $n" >/dev/null 2>&1
	code=$?
	check "fault $n exit 77 (got $code)" '[ $code -eq 77 ]'
	r=$($T recover)
	h1=$(md5a "$f")
	check "fault $n audio intact" '[ "$h0" = "$h1" ]'
	check "fault $n readable" '$T read "$f" | grep -q "format="'
	title=$($T read "$f" | grep -A3 "^tags:" | grep Title)
	echo "  fault $n: $title / recover: $r"
	left=$(ls -A $MNT/.pantry-staging 2>/dev/null | wc -l)
	check "fault $n staging empty after recover ($left)" '[ "$left" -eq 0 ]'
	# the file must still take a new write
	r=$($T write "$f" both Title="After $n")
	check "fault $n then write ok: $r" 'echo "$r" | grep -qi "write: No error\|write: Success"'
	rm -f $HOME/Development/pantry-test/orig.bin
done

echo "== scan"
mkdir -p "$MNT/Multi/Disc 1" "$MNT/Multi/Disc 2" "$MNT/Loose"
mk "$MNT/Multi/Disc 1/01 a.flac" 300 1 -c:a flac -metadata album="Double"
mk "$MNT/Multi/Disc 2/01 b.flac" 310 1 -c:a flac -metadata album="Double"
mk "$MNT/Loose/x.mp3" 320 1 -c:a libmp3lame
echo "bad" > "$MNT/Loose/broken.mp3"
out=$($T scan "$MNT")
echo "$out"
check "scan finds 3 albums" 'echo "$out" | grep -c "^album" | grep -q "^3$"'
check "multi disc one album" 'echo "$out" | grep "Double" | grep -q "tracks=2.*discfolders=1"'
check "unreadable counted" 'echo "$out" | grep "folder=$MNT/Loose" | grep -q "unreadable=1"'

echo "== plan"
out=$($T plan "$MNT/Multi" "$MNT")
echo "$out"
check "disc in name, one folder" 'echo "$out" | grep -q "pantrytest/Test Artist/Double/2-01 - Song 310"'

echo "== playlists"
mkdir -p "$MNT/Lists/Sub" "$MNT/Songs/Old"
mk "$MNT/Songs/Old/a.mp3" 330 1 -c:a libmp3lame
mk "$MNT/Songs/Old/b.mp3" 340 2 -c:a libmp3lame
printf '#EXTM3U\r\n#EXTINF:3,A\r\n../Songs/Old/a.mp3\r\n%s\r\n/other/x.mp3\r\n' "$MNT/Songs/Old/b.mp3" > "$MNT/Lists/mix.m3u"
printf '../../Songs/Old/a.mp3\n' > "$MNT/Lists/Sub/rel.m3u8"
cp "$MNT/Lists/mix.m3u" $HOME/Development/pantry-test/mix.orig
mkdir -p "$MNT/Songs/New"
mv "$MNT/Songs/Old/a.mp3" "$MNT/Songs/New/a.mp3"
r=$($T playlist "$MNT/Lists/mix.m3u" "$MNT/Songs/Old/a.mp3" "$MNT/Songs/New/a.mp3")
check "playlist updated: $r" 'echo "$r" | grep -q "affected=1 entries=1"'
check "relative entry now points at the new place" 'grep -q "^../Songs/New/a.mp3" "$MNT/Lists/mix.m3u"'
check "absolute entry untouched" 'grep -q "Songs/Old/b.mp3" "$MNT/Lists/mix.m3u"'
check "line endings and comments kept" 'grep -c "$(printf "\r")" "$MNT/Lists/mix.m3u" | grep -q "^5$"'
r=$($T playlist "$MNT/Lists/Sub/rel.m3u8" "$MNT/Songs/Old/a.mp3" "$MNT/Songs/New/a.mp3")
check "nested relative playlist: $r" 'grep -q "^../../Songs/New/a.mp3" "$MNT/Lists/Sub/rel.m3u8"'
r=$($T playlist "$MNT/Lists/mix.m3u" "$MNT/Songs/Old/zzz.mp3" "$MNT/Songs/New/zzz.mp3")
check "unrelated move leaves playlist alone: $r" 'echo "$r" | grep -q "affected=0"'
$T undo "$MNT/Lists/Sub/rel.m3u8" >/dev/null
check "undo restores playlist" 'grep -q "^../../Songs/Old/a.mp3" "$MNT/Lists/Sub/rel.m3u8"'
rm -f $HOME/Development/pantry-test/mix.orig

echo "== gap filling"
check "gaps filled by the rules" '[ "$($T gaps)" = "jobs=2 composer=1 isrc=2 genre=2 skipped=1 keep=1 first=US0000000 misc=Hip-Hop" ]'
echo "== combining lookups"
check "lookups combined by the rules" '[ "$($T combine)" = "composer=Disc Composer from=1 isrc=AA1 genre=Hip-Hop from=1 album=0 jobs=2 keep=" ]'
check "discogs release read" '$T discogs tests/discogs-sample.json | grep -q "1-1 .Never Gonna Give You Up. by .Rick Astley. 212000ms composer=.Mike Stock."'
check "discogs label and genre" '$T discogs tests/discogs-sample.json | grep -q "label=.RCA. tracks=2"'
echo "== performance"
mkdir -p "$MNT/Big"
for i in $(seq 1 40); do mkdir -p "$MNT/Big/Album $i"; done
cp "$A/04 four.m4a" $HOME/Development/pantry-test/seed.m4a
for i in $(seq 1 40); do for j in $(seq 1 25); do cp $HOME/Development/pantry-test/seed.m4a "$MNT/Big/Album $i/$(printf %02d $j) t.m4a"; done; done
rm -f $HOME/Development/pantry-test/seed.m4a
for th in 1 4; do $T scan "$MNT/Big" $th | tail -1; done

echo
echo "passed $pass failed $fail"
[ $fail -eq 0 ]
