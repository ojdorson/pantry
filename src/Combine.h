#ifndef COMBINE_H
#define COMBINE_H


#include <vector>

#include "GapFill.h"
#include "Genres.h"
#include "Matcher.h"


// Several lookups of one album, combined field by field. Source 0 is the base, normally the
// best overall match; a blank in the chosen source is filled from the next that has a value,
// and the person can pick another source for any column. Where each value came from is kept.
enum { SOURCE_FILE = -1 };		// keep what the files already say

struct Combination {
	const Album*				album = NULL;
	std::vector<MBRelease>		sources;
	// per source and album track: the index into that source's tracks, or -1
	std::vector<std::vector<int32>>	pair;
	// per field: the source the field is taken from, or SOURCE_FILE
	int32						choice[F_COUNT];
	// whether the field is written at all, and whether it replaces a value the file has
	// (else only blanks are filled)
	bool						use[F_COUNT];
	bool						overwrite[F_COUNT];
};

// The fields that can come from a lookup, in the order the window shows them.
extern const Field kCombinable[];
extern const int kCombinableCount;
bool IsAlbumField(Field field);

// Pairs the tracks of the album with those of every source, and sets the default choices:
// the base for every field it has values for, else the first source that has some.
void StartCombination(Combination& combination, const Album& album,
	const std::vector<MBRelease>& sources, const GenreList& genres);

// The value a source has for a field of an album track; empty if none, or if the track isn't
// the same recording (for the identifiers that name one).
BString SourceValue(const Combination& combination, int32 source, size_t track, Field field,
	const GenreList& genres);

// What track i gets for a field: the chosen source, else the next that has a value, else
// what the file has. *from is the source it came from, or SOURCE_FILE.
BString CombinedValue(const Combination& combination, size_t track, Field field,
	const GenreList& genres, int32* from = NULL);

// The jobs that write the combination to the files. Only values that differ from the file's
// are written.
void CombinationJobs(const Combination& combination, const GenreList& genres,
	std::vector<WriteJob>& jobs);


#endif
