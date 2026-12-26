# Pantry release notes

## 0.1.0 alpha 3

- **App menu and Preferences.** Pantry now has an App menu (About, User Guide, Preferences, Welcome guide, Quit) and a Preferences window with Library, Writing, Lookup and Genres tabs. The Discogs token and the genre-list switch are shared with CD Masher.
- **User guide** in the package, opened with Alt+H.
- **Safer matching.** Applying a weak match (under 55%) asks first. In Fill gaps you can pick another candidate release when the best match is too weak, and see per track what would be written; a report of the preview can be saved. The match note no longer ends with a doubled full stop.
- **Albums at a glance.** The Identify summary has a *Files and release* column: whether an album's files agree with its proposed match. Double-click an album in Fill gaps or Verify rips to open its detail window.
- **Discogs.** Matches from Discogs are stored as Discogs release and master IDs (they used to be placed under the MusicBrainz release ID), and the database a match came from is kept as *Match source*.
- **WAV and AIFF.** Both are read, tagged and verified. For a WAV ripped by CD Masher, Verify rips also compares the audio with the checksum CD Masher stored, and says if it has changed.
- **Back up first.** The first time a library folder is added, Pantry reminds you to back up and offers to install or open Dumbwaiter.
- Buttons renamed: *Copy tags to attributes* and *Copy attributes to tags*. Verify rips says why when no album can be checked.
- The genre list (when on) is applied to the genres Fill gaps writes; when off, genres are left as the source gives them.
