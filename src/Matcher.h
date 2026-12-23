#ifndef MATCHER_H
#define MATCHER_H


#include <vector>

#include "Library.h"
#include "MusicBrainz.h"


// What the tracks of an album would become if a release is accepted.
struct Proposal {
	MBRelease				release;
	int32					confidence = 0;	// 0 to 100
	BString					reason;			// why, in words
	std::vector<int32>		match;			// per album track: index into release.tracks, or -1
	std::vector<FieldSet>	values;			// per album track: the proposed value of each field
	int32					unmatched = 0;
};

// Scores a release against an album. The tags' own MusicBrainz IDs count most, then
// the track count, then how alike the titles are.
void BuildProposal(const Album& album, const MBRelease& release, Proposal& proposal);
// How alike two titles are, 0 to 1.
double Alike(const BString& a, const BString& b);

// "Certain", "Likely", "Best guess" or "Weak".
const char* ConfidenceWord(int32 confidence);

// The releases that may be the album, best first: the one its tags name, then a search.
status_t FindReleases(const Album& album, std::vector<Proposal>& proposals);


#endif
