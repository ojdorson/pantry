#include "Combine.h"
#include "Suite.h"


const Field kCombinable[] = { F_ALBUM, F_ALBUMARTIST, F_YEAR, F_GENRE, F_TITLE, F_ARTIST,
	F_COMPOSER, F_ISRC };
const int kCombinableCount = sizeof(kCombinable) / sizeof(kCombinable[0]);


bool
IsAlbumField(Field field)
{
	return field == F_ALBUM || field == F_ALBUMARTIST || field == F_YEAR || field == F_GENRE;
}


static BString
AlbumLevelValue(const MBRelease& release, Field field, const GenreList& genres)
{
	switch (field) {
		case F_ALBUM:
			return release.title;
		case F_ALBUMARTIST:
			return release.artist;
		case F_YEAR:
		{
			const BString& date = release.originalDate.IsEmpty() ? release.date
				: release.originalDate;
			return date.Length() >= 4 ? BString(date).Truncate(4) : BString();
		}
		case F_GENRE:
			if (!UseGenreList())
				return release.genre;
			return release.genre.IsEmpty() ? BString()
				: BString(genres.Clean(release.genre.String()).value.c_str());
		default:
			return BString();
	}
}


BString
SourceValue(const Combination& combination, int32 source, size_t track, Field field,
	const GenreList& genres)
{
	if (source < 0 || source >= (int32)combination.sources.size())
		return BString();
	const MBRelease& release = combination.sources[source];
	if (IsAlbumField(field))
		return AlbumLevelValue(release, field, genres);
	int32 index = combination.pair[source][track];
	if (index < 0)
		return BString();
	const MBTrack& found = release.tracks[index];
	switch (field) {
		case F_TITLE:
			return found.title;
		case F_ARTIST:
			return found.artist;
		case F_COMPOSER:
			return found.composer;
		case F_ISRC:
			// only for the very recording
			return SameRecording(combination.album->tracks[track], found) ? found.isrc : BString();
		default:
			return BString();
	}
}


BString
CombinedValue(const Combination& combination, size_t track, Field field, const GenreList& genres,
	int32* from)
{
	if (from != NULL)
		*from = SOURCE_FILE;
	const BString& file = combination.album->tracks[track].tags.values[field];
	int32 chosen = combination.choice[field];
	if (chosen == SOURCE_FILE || !combination.use[field]
			|| (!combination.overwrite[field] && !file.IsEmpty()))
		return file;
	BString value = SourceValue(combination, chosen, track, field, genres);
	if (!value.IsEmpty()) {
		if (from != NULL)
			*from = chosen;
		return value;
	}
	// a blank is filled from the other sources in order
	for (int32 i = 0; i < (int32)combination.sources.size(); i++) {
		if (i == chosen)
			continue;
		value = SourceValue(combination, i, track, field, genres);
		if (!value.IsEmpty()) {
			if (from != NULL)
				*from = i;
			return value;
		}
	}
	return file;
}


void
StartCombination(Combination& combination, const Album& album,
	const std::vector<MBRelease>& sources, const GenreList& genres)
{
	combination.album = &album;
	combination.sources = sources;
	combination.pair.clear();
	for (const MBRelease& release : sources) {
		Proposal proposal;
		BuildProposal(album, release, proposal);
		combination.pair.push_back(proposal.match);
	}
	for (int i = 0; i < F_COUNT; i++) {
		combination.choice[i] = SOURCE_FILE;
		combination.use[i] = false;
		combination.overwrite[i] = false;
	}
	for (int i = 0; i < kCombinableCount; i++) {
		Field field = kCombinable[i];
		int32 best = SOURCE_FILE;
		int32 bestCount = 0;
		// the base wins unless it has fewer values than another source
		for (int32 s = 0; s < (int32)sources.size(); s++) {
			int32 count = 0;
			for (size_t t = 0; t < album.tracks.size(); t++)
				count += !SourceValue(combination, s, t, field, genres).IsEmpty();
			if (count > bestCount) {
				best = s;
				bestCount = count;
			}
			if (s == 0 && count == (int32)album.tracks.size()) {
				best = 0;
				break;
			}
		}
		combination.choice[field] = best;
		// what the files already have is kept until the person asks for the lookup's
		combination.use[field] = best != SOURCE_FILE;
	}
}


void
CombinationJobs(const Combination& combination, const GenreList& genres,
	std::vector<WriteJob>& jobs)
{
	const Album& album = *combination.album;
	for (size_t t = 0; t < album.tracks.size(); t++) {
		const Track& track = album.tracks[t];
		if (!track.readable)
			continue;
		WriteJob job;
		job.path = track.path;
		bool any = false;
		for (int i = 0; i < kCombinableCount; i++) {
			Field field = kCombinable[i];
			if (!combination.use[field])
				continue;
			int32 from;
			BString value = CombinedValue(combination, t, field, genres, &from);
			if (from == SOURCE_FILE || value.IsEmpty() || value == track.tags.values[field])
				continue;
			job.tags[field] = value;
			job.attributes[field] = value;
			any = true;
		}
		if (!any)
			continue;
		job.summary = "combined lookups";
		jobs.push_back(job);
	}
}
