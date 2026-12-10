#ifndef PLAYLIST_H
#define PLAYLIST_H


#include <String.h>

#include <map>
#include <vector>


// M3U and M3U8 playlists that list files Pantry has moved.

typedef std::map<BString, BString> MoveMap;	// old path to new path

// Every playlist below the folders. Hidden folders are skipped.
void FindPlaylists(const std::vector<BString>& folders, std::vector<BString>& playlists);

// The playlists that list at least one of the files.
void AffectedPlaylists(const std::vector<BString>& playlists, const MoveMap& moves,
	std::vector<BString>& affected);

// Points the playlist at the new places, keeping each line's own style (absolute or relative
// to the playlist), and logs the old text for undoing. entries is how many lines changed.
status_t UpdatePlaylist(const BString& path, const MoveMap& moves, int32& entries,
	BString& error);


#endif
