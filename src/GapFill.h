#ifndef GAP_FILL_H
#define GAP_FILL_H


#include <vector>

#include "Genres.h"
#include "Matcher.h"
#include "Writer.h"


// What is missing from an album's files that a matched release can supply, and nothing
// else: a value a file already has is never replaced.
struct GapCounts {
	int32	composer = 0;
	int32	isrc = 0;
	int32	recording = 0;
	int32	ids = 0;		// other MusicBrainz identifiers
	int32	genre = 0;
	int32	skipped = 0;	// tracks the release can't be confirmed to describe
};

// Whether a track of the album is the very recording a release track describes: the same
// recording ID, or the same title and about the same length.
bool SameRecording(const Track& track, const MBTrack& candidate);

// Jobs that fill the gaps of the album from the proposal. "genres" cleans a genre that comes
// from the release; a genre such as "Misc" counts as missing. An ISRC is only taken from a
// track confirmed as the same recording.
void FindGaps(const Album& album, const Proposal& proposal, const GenreList& genres,
	std::vector<WriteJob>& jobs, GapCounts& counts);

// Whether the track lacks something a lookup could supply.
bool HasGaps(const Track& track);

// Genres that mean "nobody looked": they are replaced when a lookup has something.
bool IsPlaceholderGenre(const BString& genre);


#endif
