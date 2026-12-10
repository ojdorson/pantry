#ifndef ORGANIZE_H
#define ORGANIZE_H


#include <String.h>

#include <vector>

#include "Library.h"


struct Move {
	BString	from;
	BString	to;
	bool	conflict = false;	// something is already at the target
};

// Where each track of an album belongs below root: Artist/Album/NN - Title.ext, with the
// disc in the name (2-01 - Title) when the album has several, and compilations under their
// own folder.
// Tracks already in place are left out.
void PlanMoves(const Album& album, const BString& root, const BString& compilations,
	std::vector<Move>& moves);

// Where the artist folders live for an album found below a library folder: two levels
// above the album, but never above the library folder itself.
BString AlbumRoot(const Album& album, const BString& library);

// A name that is safe as a single path component on BFS.
BString SafeComponent(const BString& name);


#endif
