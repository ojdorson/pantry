#ifndef LIBRARY_H
#define LIBRARY_H


#include <String.h>

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

#include "Attributes.h"
#include "TagIO.h"


struct Track {
	BString			path;
	BString			name;
	time_t			created = 0;
	int32			folderDisc = 0;		// from a "Disc 2" folder, when the tags have no disc
	bool			readable = false;
	TagInfo			tags;
	AttributeState	attributes;
};


// Where a difference between the tags and the attributes came from.
enum Origin {
	ORIGIN_UNKNOWN,		// can't tell: both changed, or the two were never in agreement
	ORIGIN_TAGS,		// the tags changed (or the attribute is missing)
	ORIGIN_ATTRIBUTES	// the attribute was edited (or the tag is missing)
};

struct Difference {
	Field		field;
	BString		tag;
	BString		attribute;
	Origin		origin;
	bool		twin = false;	// only the Audio:/Media: pair disagrees
};

void FindDifferences(const Track& track, std::vector<Difference>& differences);


// The files of one album: a folder with audio in it, or a folder whose subfolders are its
// discs.
struct Album {
	BString				folder;
	BString				name;		// what its tracks say, else the folder's name
	BString				artist;
	bool				discFolders = false;
	std::vector<Track>	tracks;
	int32				unreadable = 0;
	int32				missingAttributes = 0;	// tracks without the attributes
	int32				differing = 0;			// tracks whose two sides disagree
	int32				tagsChanged = 0;
	int32				attributesEdited = 0;
	int32				needsReview = 0;		// tracks Pantry matched with doubt

	// the same album in other folders (another format); only the first is listed
	std::vector<std::shared_ptr<Album>>	copies;

	// the album tag most tracks agree on, and the artist
	void Summarize();

	// whether another folder holds the same album: same name, artist and track count, and no
	// different MusicBrainz release
	bool IsCopyOf(const Album& other) const;
};

typedef std::shared_ptr<Album> AlbumPointer;

// The track of the first album that a track of a copy corresponds to, by disc and number,
// else by position when the albums have the same length; -1 if none.
int32 CounterpartIndex(const Album& first, const Album& copy, size_t index);

struct ScanReport {
	int32	files = 0;
	int32	albums = 0;
	bigtime_t	listTime = 0;
	bigtime_t	readTime = 0;
};

// Finds every album below a folder and reads its files with several threads. found is
// called from the scanning thread, once per finished album. Hidden folders are skipped.
ScanReport ScanFolder(const BString& folder, const std::atomic<bool>& cancel, int threads,
	const std::function<void(AlbumPointer)>& found);


// The tracks in the order a person would play them: disc, track number, name.
// The disc a track is on: its tag, else the folder it sits in, else 1.
int32 DiscOf(const Track& track);

void SortTracks(std::vector<Track>& tracks);


#endif
