#ifndef COVER_H
#define COVER_H


#include <String.h>

#include <vector>


// One picture of a release in the Cover Art Archive, with the web addresses of its sizes.
struct CoverImage {
	BString	kind;		// "Front", "Back", "Booklet", ...
	BString	original;
	BString	large;		// 1200 px on the long side
	BString	medium;		// 500 px
	BString	small;		// 250 px
};

// Lists what the Cover Art Archive holds for a release. B_ENTRY_NOT_FOUND if nothing.
status_t ListCovers(const BString& releaseID, std::vector<CoverImage>& images);

// Downloads a picture into the user's cache, once, and gives its path.
status_t CachedDownload(const BString& url, BString& path);


// A picture ready to embed with no side longer than edge (0 keeps its size). A JPEG or PNG
// that already fits and is small enough is used as it is; anything else becomes a JPEG in
// the cache. The path is the source itself when nothing had to change.
status_t PrepareCover(const BString& source, int32 edge, BString& path);

// Pictures lying in a folder, the usual cover names first.
void FolderImages(const BString& folder, std::vector<BString>& paths);


#endif
