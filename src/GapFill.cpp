#include "GapFill.h"
#include "Suite.h"

#include <stdlib.h>


bool
IsPlaceholderGenre(const BString& genre)
{
	BString plain(genre);
	plain.Trim();
	return plain.IsEmpty() || GenreList::IsPlaceholderWord(plain.String());
}


bool
HasGaps(const Track& track)
{
	if (!track.readable)
		return false;
	const FieldSet& v = track.tags.values;
	return v[F_COMPOSER].IsEmpty() || v[F_ISRC].IsEmpty() || v[F_MB_RECORDING].IsEmpty()
		|| IsPlaceholderGenre(v[F_GENRE]);
}


bool
SameRecording(const Track& track, const MBTrack& candidate)
{
	const BString& recording = track.tags.values[F_MB_RECORDING];
	if (!recording.IsEmpty() && !candidate.recordingID.IsEmpty())
		return recording.ICompare(candidate.recordingID) == 0;
	if (Alike(track.tags.values[F_TITLE], candidate.title) < 0.85)
		return false;
	if (track.tags.lengthMs > 0 && candidate.lengthMs > 0
			&& abs(track.tags.lengthMs - candidate.lengthMs) > 3000)
		return false;
	return true;
}


void
FindGaps(const Album& album, const Proposal& proposal, const GenreList& genres,
	std::vector<WriteJob>& jobs, GapCounts& counts)
{
	for (size_t i = 0; i < album.tracks.size() && i < proposal.match.size(); i++) {
		const Track& track = album.tracks[i];
		if (!track.readable || proposal.match[i] < 0)
			continue;
		const MBTrack& found = proposal.release.tracks[proposal.match[i]];
		const FieldSet& have = track.tags.values;
		if (!SameRecording(track, found)) {
			if (HasGaps(track))
				counts.skipped++;
			continue;
		}

		WriteJob job;
		job.path = track.path;
		bool any = false;
		auto set = [&](Field field, const BString& value, int32& counter) {
			if (value.IsEmpty())
				return;
			job.tags[field] = value;
			job.attributes[field] = value;
			counter++;
			any = true;
		};
		int32 ignore = 0;
		if (have[F_COMPOSER].IsEmpty())
			set(F_COMPOSER, found.composer, counts.composer);
		if (have[F_ISRC].IsEmpty())
			set(F_ISRC, found.isrc, counts.isrc);
		if (have[F_MB_RECORDING].IsEmpty())
			set(F_MB_RECORDING, found.recordingID, counts.recording);
		if (have[F_MB_TRACK].IsEmpty())
			set(F_MB_TRACK, found.trackID, counts.ids);
		if (have[F_MB_ARTIST].IsEmpty())
			set(F_MB_ARTIST, found.artistID, ignore);
		if (proposal.release.source == "Discogs") {
			if (have[F_DISCOGS_RELEASE].IsEmpty())
				set(F_DISCOGS_RELEASE, proposal.release.id, ignore);
			if (have[F_DISCOGS_MASTER].IsEmpty())
				set(F_DISCOGS_MASTER, proposal.release.masterID, ignore);
		} else {
			if (have[F_MB_RELEASE].IsEmpty())
				set(F_MB_RELEASE, proposal.release.id, ignore);
			if (have[F_MB_RELEASEGROUP].IsEmpty())
				set(F_MB_RELEASEGROUP, proposal.release.groupID, ignore);
		}
		if (have[F_MATCH_SOURCE].IsEmpty())
			set(F_MATCH_SOURCE, proposal.release.source, ignore);
		if (have[F_MB_ALBUMARTIST].IsEmpty())
			set(F_MB_ALBUMARTIST, proposal.release.artistID, ignore);
		if (IsPlaceholderGenre(have[F_GENRE]) && !proposal.release.genre.IsEmpty()) {
			GenreResult cleaned = genres.Clean(proposal.release.genre.String());
			if (!UseGenreList())
				set(F_GENRE, proposal.release.genre, counts.genre);
			else if (cleaned.unknown.empty() && !cleaned.value.empty())
				set(F_GENRE, cleaned.value.c_str(), counts.genre);
		}
		if (!any)
			continue;
		job.summary = "filled gaps from MusicBrainz";
		job.confidence = proposal.confidence;
		jobs.push_back(job);
	}
}
