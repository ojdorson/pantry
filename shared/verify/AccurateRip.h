#ifndef ACCURATE_RIP_H
#define ACCURATE_RIP_H


#include <String.h>
#include <SupportDefs.h>

#include <vector>


struct ARSubmission {
	uint8	confidence = 0;	// how many rippers agreed
	uint32	crc = 0;		// the track's checksum, version 1 or 2
	uint32	crc450 = 0;		// the same kind of checksum over sector 450 of the track alone
	int32	set = 0;		// which answer it came in: one set of rips of one pressing
};

// What AccurateRip knows about a disc: for each track, the checksums people submitted.
struct ARDisc {
	bool found = false;
	BString note;	// when nothing was found: why, with the address asked
	std::vector<std::vector<ARSubmission> > tracks;	// in disc order
};

// How many audio tracks the offsets describe (the array has empty slots after the last).
int32 AccurateRipTrackCount(const std::vector<uint32>& offsets, int32 firstTrack);

// Asks AccurateRip about a disc. offsets are as in Disc: the lead-out first, then each
// track's start frame (150 frames of pregap included). Not found is B_OK with found false.
status_t FetchAccurateRip(const std::vector<uint32>& offsets, int32 firstTrack, uint32 cddbID,
	ARDisc& disc);

// Both checksum versions of a ripped track's samples (a WAV file with the 44 byte
// header). The first and last tracks of a disc leave out their outer five sectors.
bool AccurateRipChecksums(const BString& wav, bool firstTrack, bool lastTrack, uint32& v1,
	uint32& v2);

// The best confidence among submissions matching either checksum, or -1 if none does.
// version tells which one matched.
int32 AccurateRipMatch(const ARDisc& disc, int32 track, uint32 v1, uint32 v2, int32& version);
// The same, and which set of rips the best match came from.
int32 AccurateRipMatchSet(const ARDisc& disc, int32 track, uint32 v1, uint32 v2, int32& version,
	int32& set);

// Slides a window of sector 450 of a ripped track over +-range samples and looks for one whose
// checksum some submission has. shift is how far the track's audio would have to move: the
// drive's real offset is the one used plus shift. False if none does or the track is too short.
bool AccurateRipFindOffset(const ARDisc& disc, int32 track, const BString& wav, int32 range,
	int32& shift, int32& set);


#endif
