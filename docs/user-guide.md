# Pantry user guide

Pantry looks after the music you already have: it identifies albums, fixes and fills in their tags, tidies
genres, checks rips, finds duplicates and puts files where their tags say they belong. It never changes a
file without showing you what will change first, and every change can be undone from History.

## Before you start

- **Keep a backup.** Pantry writes into your files. The previews and the undo are careful, but a copy of
  your library is cheap insurance, and Dumbwaiter exists for that.
- Pantry works with FLAC, Apple Lossless (M4A), MP3, AAC, Ogg Vorbis and Opus. It reads WAV and AIFF files too.
- It writes two kinds of information: **tags** inside the files, which every player understands, and **BFS
  attributes**, which Tracker shows as columns and Find can search. An **index** makes an attribute searchable
  quickly. Pantry keeps the two in step and creates the indexes for you (Library > Set up indexes).
- Pantry writes the artist, album and similar fields under both their `Audio:` and `Media:` names, because
  Haiku's own apps use both. That is the "Write both Audio: and Media: attributes" choice in the Options menu.

## Adding your music

Choose **Library > Add music folder** (Alt+O). Pantry reads the files and lists
the artists and albums. The folders you add are shared with CD Masher and Dumbwaiter, so you only do this once.
**Rescan library** (Alt+R) reads them again after you change files outside Pantry.

## The Albums tab

The top section is the selection: library folders, artists and albums. What you choose there is what the tabs below
work on. A bold name means the album still has something for you to look at.

### Identify and tag
1. Choose **Look up details** (Alt+L). Pantry searches MusicBrainz for each album and scores the match.
2. The list shows the proposed release and a confidence. The words mean:
   - **Certain**: the files already carry this release's ID.
   - **Likely**: titles and track counts agree very well.
   - **Best guess** and **Weak**: a possible match only; check it before you use it.
3. **Apply confident matches** writes the albums whose match is confident. Choose a single album to see it track by track:
   for each field the table shows what is *in the file*, what is *in the attributes* and what the release *proposes*.
   The **Release** menu lists other candidate releases; pick another one if the first is wrong.
4. **Apply match** writes the proposal. **Look up in browser** opens the release page.
5. **Update attributes from files** copies tags into the BFS attributes; **Update files from attributes** goes the other
   way. Pantry remembers what each side held last time, so it knows which one you changed, and asks when both changed.

### Album art
Shows the cover found at the Cover Art Archive. Choose a size for the lossless and lossy copies, use a file you
have, or search the web (Pantry watches Downloads and the Desktop for the picture you save). The cover is embedded in every
file of the album; saving a copy in the album folder is optional.

### ReplayGain
Measures loudness so players can play every album at the same level. Only tags are written; the sound is never changed.
Each track gets a track gain and the album gets an album gain. Measure one album, or all albums without it.

### Fill gaps
Fills in what tracks lack: composer, ISRC, recording ID and genre. A value a file already has is never replaced, and a
track gets values only when it is the very same recording as the release's track. An album whose best match is weak is
left alone; select it and choose **Use another match** to pick the right release yourself.

### Verify rips
For albums ripped from a CD in a lossless format, checks every track against the AccurateRip and CUETools databases
without needing the disc. Only lookups are made; nothing is sent. **Record the results** saves them with the album.

## To do
One row for each problem (tags and attributes differ, no ReplayGain, a file Pantry can't read), with the album and
the action that fixes it. Double-click a row to open the album; the buttons at the top act on the rows you select.

## Genres
Pantry keeps one list of genre names for every MediaMise app, with sub-genres. A sub-genre is written with its
parent ("Jazz; Acid Jazz"), and several genres are sorted and joined with "; ". Spellings are folded together:
"hip hop" and "Hip Hop" become "Hip-Hop". The **Genres** tab shows the list; the **Custom** tab holds genres you add; the
**Library** tab shows the genres your files use now and what each would become.

Here you can see which genres in your files would change and choose which to apply. Genres that come from lookups
(Fill gaps and Advanced tagging) are cleaned through the list only when the shared genre-list switch is on; it is off
by default, and CD Masher's Genres tab turns it on for every app. A genre the list doesn't know, and words like
"Misc", are written as **Needs Research** so they are easy to find; Fill gaps replaces them when a lookup has
something better.

## Duplicates
Finds the same album twice in the same format. The folder with the fullest tags stays; the extras go to the Trash and
can be put back.

## Folders
Shows where each file would move so that it sits in Artist/Album/NN - Title. Nothing moves until you press **Move
files**. Multi-disc albums get a "Disc N" folder, and various-artists albums go in "Compilations".

## History
Every change Pantry makes in the last 30 days, one row per file. Select rows and choose **Undo** to put the old
values back.

## Library menu
Add and remove music folders, rescan, look up, **Advanced tagging** (Alt+T: combine MusicBrainz and Discogs for one
album, choosing the source for each column), **Set up indexes**, **Open query** (saved Find queries), and Quit.

## Questions

**Why did Pantry not apply a match?** Only confident matches are applied together. Check the others by hand.

**Why are some albums "Needs review"?** The best match was below the confidence Pantry trusts. Pick another release
from the Release menu, or leave the album alone.

**Does Pantry send my music anywhere?** No. It sends album names, track counts and IDs to MusicBrainz and Discogs
to find releases, and nothing else.

**How do I undo a whole session?** History lists everything; select all rows and choose Undo.
