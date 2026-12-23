#!/bin/bash
# Builds a throwaway volume with a messy library for trying the window by hand.
export LC_ALL=en_US.UTF-8
T=$HOME/Development/src/pantry/tests/objects.x86_64-cc15-release/pantry-test
SRC="/1TB SSD/Music (FLAC)/The Doors"
IMG=$HOME/Development/pantry-test/pantry-gui.img
[ -d /pantrygui ] && { unmount /pantrygui 2>/dev/null; rm -rf /pantrygui/*; rmdir /pantrygui; }
rm -f $IMG; dd if=/dev/zero of=$IMG bs=1M count=700 2>/dev/null
DEV=$(diskimage register $IMG | grep -o '/dev/[^" ]*' | head -1)
mkfs -q -t bfs $DEV pantrygui >/dev/null 2>&1; mountvolume pantrygui >/dev/null 2>&1
for i in 1 2 3 4 5 6 7 8 9 10; do [ -d /pantrygui ] && break; sleep 1; done
M=/pantrygui/Music
mkdir -p "$M/Unsorted/doors"
for f in "$SRC"/*/*.flac; do
  g() { ffprobe -v error -show_entries format_tags=$1 -of default=nw=1:nk=1 "$f"; }
  ffmpeg -nostdin -v error -y -i "$f" -map 0:a -c copy -map_metadata -1 \
    -metadata artist="$(g artist)" -metadata album="$(g album)" -metadata title="$(g title)" \
    -metadata track="$(g track)" "$M/Unsorted/doors/$(basename "$f")"
done
mkdir -p "$M/Tone Test"
for i in 1 2 3; do
  ffmpeg -nostdin -v error -y -f lavfi -i "sine=frequency=$((300+i*100)):duration=3" -metadata title="Tone $i" \
    -metadata artist="Sine Wave" -metadata album="Tone Test" -metadata "MusicBrainz Album Id=2d4729f8-5b06-3303-83e7-73743c50a603" -metadata track=$i -c:a libmp3lame "$M/Tone Test/0$i.mp3"
done
printf '#EXTM3U\n#EXTINF:100,Strange Days\nUnsorted/doors/01 - Strange Days.flac\nUnsorted/doors/02 - You'"'"'re Lost Little Girl.flac\n' > "$M/mix.m3u"
mkdir -p "$M/Band/Rec" "$M/Band/Rec (FLAC)"
for i in 1 2 3; do
  ffmpeg -nostdin -v error -y -f lavfi -i "sine=frequency=$((500+i*50)):duration=3" -metadata title="Song $i" \
    -metadata artist="Band" -metadata album="Rec" -metadata track=$i -c:a libmp3lame "$M/Band/Rec/0$i.mp3"
  ffmpeg -nostdin -v error -y -f lavfi -i "sine=frequency=$((500+i*50)):duration=3" -metadata title="Song $i" \
    -metadata artist="Band" -metadata album="Rec" -metadata track=$i -c:a flac "$M/Band/Rec (FLAC)/0$i.flac"
done
$T setfolder "$M" w
echo "device $DEV"
