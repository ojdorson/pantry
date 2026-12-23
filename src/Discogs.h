#ifndef DISCOGS_H
#define DISCOGS_H


#include <String.h>

#include <vector>

#include "MusicBrainz.h"


// Discogs releases, in the same shape as MusicBrainz ones so the two can be combined. Needs the
// shared token; without it every call returns B_NOT_ALLOWED.
status_t DiscogsSearch(const BString& album, const BString& artist, int32 trackCount,
	std::vector<MBRelease>& found);

status_t DiscogsFetch(const BString& id, MBRelease& release);

// Pure parsing, for tests: a release as Discogs's JSON gives it.
status_t DiscogsParseRelease(const BString& json, MBRelease& release);

// "3:45" gives 225000, or 0.
int32 DiscogsDuration(const BString& text);


#endif
