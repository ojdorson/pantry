#ifndef REVERIFY_H
#define REVERIFY_H


#include <String.h>

#include <atomic>
#include <vector>

#include "Library.h"


// Checks a ripped album against AccurateRip and the CUETools Database without the disc. The
// table of contents is worked out from the lengths of the files, which is exact for a rip made
// of whole sectors. Only lookups are made; nothing is ever submitted.
enum VerifyState {
	VERIFY_NOT_CHECKED,		// the album isn't a lossless CD rip, see note
	VERIFY_UNKNOWN,			// the databases don't know the disc
	VERIFY_ALL,				// every track matches
	VERIFY_SOME,			// some tracks match
	VERIFY_NONE,			// the databases know the disc and no track matches
	VERIFY_FAILED			// a lookup or a decode failed, see note
};

struct VerifiedTrack {
	BString	path;
	int32	accurateRip = -1;	// confidence, -1 if no match
	int32	ctdb = -1;
	bool	checked = false;
};

struct VerifyResult {
	VerifyState					state = VERIFY_NOT_CHECKED;
	BString						note;
	std::vector<VerifiedTrack>	tracks;
	int32						accurateRipMatches = 0;
	int32						ctdbMatches = 0;
	bool						accurateRipKnown = false;
	bool						ctdbKnown = false;
};

// Whether the album can be checked: lossless, CD format, every track of one disc present.
// If not, why.
bool CanVerify(const Album& album, BString& why);

// The AccurateRip and CTDB ids from track lengths in sectors (588 samples each).
void TocFromFrames(const std::vector<int32>& frames, std::vector<uint32>& offsets,
	uint32& cddbID);

VerifyResult VerifyAlbum(const Album& album, const std::atomic<bool>* cancel);

// Records the outcome on the files as Rip: attributes, for the tracks that matched.
void RecordVerification(const VerifyResult& result);


#endif
