#ifndef CTDB_H
#define CTDB_H


#include <String.h>
#include <SupportDefs.h>

#include <vector>


// One rip in the CUETools Database: how many people's rips agree with it, and the CRC-32 of
// each track's samples.
struct CTDBEntry {
	int32				confidence = 0;
	uint32				discCRC = 0;
	BString				id;
	std::vector<uint32>	trackCRCs;
	BString				toc;		// as the database has it
	BString				parityURL;	// where its recovery data is, if it has any
	int32				npar = 0;	// syndromes per part in that data
	int32				stride = 0;	// in stereo samples
};

// What the CUETools Database (CTDB) knows about a disc. It holds checksums of rips other
// people made, like AccurateRip, and a recovery record that can repair a damaged rip. Only
// the lookup is used here.
struct CTDBDisc {
	bool found = false;
	BString note;	// when nothing was found: why, with the address asked
	BString toc;	// what was asked about
	std::vector<CTDBEntry> entries;
};

// Asks the database about a disc. offsets are as in Disc: the lead-out first, then each
// track's start frame (150 frames of pregap included). Not found is B_OK with found false.
status_t FetchCTDB(const std::vector<uint32>& offsets, int32 firstTrack, CTDBDisc& disc);

// Downloads an entry's recovery data: npar * stride * 2 values (little-endian 16 bit) of
// 2 * entry.stride each, in the order of CTDBRepair.h.
status_t FetchCTDBParity(const CTDBEntry& entry, std::vector<uint16>& syndromes);

// The confidence of the rips whose CRC for this track (0 for the first) equals crc, added up,
// or -1 if none does.
int32 CTDBMatch(const CTDBDisc& disc, int32 track, uint32 crc);


// The CRC-32 over the samples of a WAV file left after dropping some bytes at the start and
// at the end.
bool SamplesCRCTrimmed(const BString& wav, int64 skipStart, int64 skipEnd, uint32& crc);

// CTDBMatch for a decoded track, also trying the trimmed checksums the database keeps for the
// first and last track of a disc. number counts from 0; plain is the CRC of all the samples.
int32 CTDBMatchTrack(const CTDBDisc& disc, int32 number, int32 tracks, const BString& wav,
	uint32 plain);


#endif
