#ifndef MUSICBRAINZ_H
#define MUSICBRAINZ_H


#include <String.h>

#include "Fields.h"

#include <vector>


struct MBTrack {
	int32	disc = 1;
	int32	position = 0;
	BString	title;
	BString	artist;
	BString	artistID;
	BString	recordingID;
	BString	trackID;
	int32	lengthMs = 0;
	BString	composer;
	BString	isrc;
};

struct MBRelease {
	BString	source = "MusicBrainz";	// which database this came from
	BString	label;
	BString	id;
	BString	title;
	BString	artist;
	BString	artistID;
	BString	date;			// when this release came out
	BString	originalDate;	// when the album first came out, from its release group
	BString	country;
	BString	status;
	BString	groupID;
	BString	masterID;		// Discogs: the master release this belongs to
	BString	type;
	BString	genre;			// the one most people gave the album, if any
	int32	discCount = 1;
	int32	score = 0;		// MusicBrainz's own search score, 0 to 100
	std::vector<MBTrack> tracks;
};

status_t FetchRelease(const BString& id, MBRelease& release);
// Releases that may be the album, best first, with their tracks.
status_t SearchReleases(const BString& album, const BString& artist, int32 trackCount,
	std::vector<MBRelease>& found);


#endif
