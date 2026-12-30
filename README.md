# Pantry

Identify, tag and organise a music library on Haiku. See the [user guide](docs/user-guide.md).

Pantry reads the tags inside your files and the attributes Haiku keeps on them,
finds albums on MusicBrainz, and shows what it would change beside what is there
now. Nothing is written until you press a button. Every change is logged for 30
days and can be undone, and a file is never left half written: the new copy is
built in another folder, its sound is compared with the original's, and it is
renamed into place in one step.

- Identify and tag: albums found in your music folders, match against MusicBrainz,
  update attributes from tags or tags from attributes.
- Folders: previews moving files to Artist/Album/NN - Title, with Disc N folders
  and a Compilations folder, before anything moves.
- History: the last 30 days of changes, with undo.

Formats: MP3, FLAC, Ogg Vorbis, Opus, M4A (AAC and ALAC), WAV and AIFF.

## Building

On Haiku, with `taglib2_devel` and `zlib_devel` installed:

    make

The user guide page, `docs/index.html`, is made from `docs/user-guide.md` with
[haiku-userguide](https://github.com/ojdorson/haiku-userguide)'s `md2html.py` whenever the
guide changes.

`tests/` holds a command line driver and `run-tests.sh`, which builds a throwaway
BFS disk image and checks reads, writes, undo, interrupted writes, scanning and
speed against ffmpeg.

## Licence

MIT. TagLib is linked dynamically.
