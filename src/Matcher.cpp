#include "Matcher.h"

#include <ctype.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>


static BString
Simple(const BString& text)
{
	BString plain(PlainPunctuation(text)), out;
	for (const char* c = plain.String(); *c != '\0'; c++) {
		unsigned char ch = *c;
		if (isalnum(ch) || ch >= 0x80)
			out << (char)tolower(ch);
		else if (!out.IsEmpty() && out[out.Length() - 1] != ' ')
			out << ' ';
	}
	out.Trim();
	return out;
}


// Dice coefficient on word pairs; 1 for equal text.
double
Alike(const BString& a, const BString& b)
{
	BString x = Simple(a), y = Simple(b);
	if (x == y)
		return 1;
	if (x.Length() < 2 || y.Length() < 2)
		return 0;
	std::map<std::string, int> pairs;
	for (int i = 0; i + 1 < x.Length(); i++)
		pairs[std::string(x.String() + i, 2)]++;
	int shared = 0;
	for (int i = 0; i + 1 < y.Length(); i++) {
		auto found = pairs.find(std::string(y.String() + i, 2));
		if (found != pairs.end() && found->second > 0) {
			found->second--;
			shared++;
		}
	}
	return 2.0 * shared / ((x.Length() - 1) + (y.Length() - 1));
}


const char*
ConfidenceWord(int32 confidence)
{
	if (confidence >= 95)
		return "Certain";
	if (confidence >= 80)
		return "Likely";
	if (confidence >= 55)
		return "Best guess";
	return "Weak";
}


void
BuildProposal(const Album& album, const MBRelease& release, Proposal& proposal)
{
	proposal.release = release;
	const size_t count = album.tracks.size();
	proposal.match.assign(count, -1);
	proposal.values.assign(count, FieldSet());
	proposal.unmatched = 0;

	std::set<int> used;
	int byRecording = 0, byPosition = 0, byTitle = 0;
	double titleSum = 0;
	for (size_t i = 0; i < count; i++) {
		const TagInfo& tags = album.tracks[i].tags;
		int found = -1;

		const BString& recording = tags.values[F_MB_RECORDING];
		if (!recording.IsEmpty()) {
			for (size_t j = 0; j < release.tracks.size() && found < 0; j++) {
				if (!used.count(j) && release.tracks[j].recordingID.ICompare(recording) == 0) {
					found = j;
					byRecording++;
				}
			}
		}
		if (found < 0) {
			int disc = DiscOf(album.tracks[i]);
			int number = atoi(tags.values[F_TRACK].String());
			for (size_t j = 0; j < release.tracks.size() && found < 0 && number > 0; j++) {
				const MBTrack& track = release.tracks[j];
				if (!used.count(j) && track.position == number
					&& (track.disc == disc || release.discCount == 1)) {
					found = j;
					byPosition++;
				}
			}
		}
		if (found < 0) {
			double best = 0.6;
			for (size_t j = 0; j < release.tracks.size(); j++) {
				if (used.count(j))
					continue;
				double alike = Alike(tags.values[F_TITLE], release.tracks[j].title);
				if (alike > best) {
					best = alike;
					found = j;
				}
			}
			if (found >= 0)
				byTitle++;
		}
		if (found < 0) {
			proposal.unmatched++;
			continue;
		}
		used.insert(found);
		proposal.match[i] = found;
		titleSum += Alike(tags.values[F_TITLE], release.tracks[found].title);

		const MBTrack& track = release.tracks[found];
		FieldSet& values = proposal.values[i];
		values[F_TITLE] = track.title;
		values[F_ARTIST] = track.artist;
		values[F_ALBUM] = release.title;
		values[F_ALBUMARTIST] = release.artist;
		// the year an album is known by is when it first came out, not this pressing's
		const BString& yearSource
			= release.originalDate.Length() >= 4 ? release.originalDate : release.date;
		values[F_YEAR] = yearSource.Length() >= 4 ? BString(yearSource).Truncate(4) : BString();
		// a genre somebody already chose is never replaced; the release's is only a start
		values[F_GENRE] = tags.values[F_GENRE].IsEmpty() ? release.genre : tags.values[F_GENRE];
		values[F_COMPOSER] = track.composer;
		values[F_ISRC] = track.isrc;
		values[F_RELEASEDATE] = release.date;
		values[F_TRACK] << track.position;
		values[F_DISC] << track.disc;
		if (release.source == "Discogs") {
			values[F_DISCOGS_RELEASE] = release.id;
			values[F_DISCOGS_MASTER] = release.masterID;
		} else {
			values[F_MB_RELEASE] = release.id;
			values[F_MB_RELEASEGROUP] = release.groupID;
		}
		values[F_MATCH_SOURCE] = release.source;
		values[F_MB_RECORDING] = track.recordingID;
		values[F_MB_TRACK] = track.trackID;
		values[F_MB_ARTIST] = track.artistID;
		values[F_MB_ALBUMARTIST] = release.artistID;
	}

	if (count == 0) {
		proposal.confidence = 0;
		return;
	}
	const size_t matched = count - proposal.unmatched;
	double score = 0;
	BString reason;
	bool named = false;
	for (const Track& track : album.tracks)
		named = named || track.tags.values[F_MB_RELEASE].ICompare(release.id) == 0;

	if (named && matched == count && release.tracks.size() == count) {
		score = 100;
		reason = "The files already name this release";
	} else {
		double coverage = (double)matched / std::max(count, release.tracks.size());
		double titles = matched > 0 ? titleSum / matched : 0;
		score = 100 * (0.55 * coverage + 0.45 * titles);
		if (album.tracks.size() != release.tracks.size())
			reason << "Track counts differ (" << (int32)count << " files, "
				<< (int32)release.tracks.size() << " on the release). ";
		if (titles < 0.8)
			reason << "Titles differ. ";
		if (reason.IsEmpty()) {
			reason = byRecording == (int)count
				? "Every track matches by its recording, which editions share"
				: "Titles and track count agree";
		}
		if (!album.name.IsEmpty() && Alike(album.name, release.title) < 0.5)
			score -= 10;
	}
	// only the release ID in the files tells editions apart: they share titles, recordings
	// and track counts
	if (!named)
		score = std::min(score, 79.0);
	proposal.confidence = (int32)std::max(0.0, std::min(100.0, score));
	proposal.reason = reason;
}


status_t
FindReleases(const Album& album, std::vector<Proposal>& proposals)
{
	proposals.clear();
	std::vector<MBRelease> candidates;

	// the release most files name comes first
	std::map<BString, int> named;
	for (const Track& track : album.tracks) {
		if (!track.tags.values[F_MB_RELEASE].IsEmpty())
			named[track.tags.values[F_MB_RELEASE]]++;
	}
	BString chosen;
	int chosenCount = 0;
	for (const auto& entry : named) {
		if (entry.second > chosenCount) {
			chosen = entry.first;
			chosenCount = entry.second;
		}
	}
	status_t status = B_ENTRY_NOT_FOUND;
	bool namedMissing = false;
	if (!chosen.IsEmpty()) {
		MBRelease release;
		// the release the files name is the one that matters most: one more try
		if (FetchRelease(chosen, release) == B_OK || FetchRelease(chosen, release) == B_OK)
			candidates.push_back(release);
		else
			namedMissing = true;
	}
	std::vector<MBRelease> found;
	// files that name their release need no search: one fetch says all there is to know
	if (candidates.empty())
		status = SearchReleases(album.name, album.artist, (int32)album.tracks.size(), found);
	for (const MBRelease& release : found) {
		bool known = false;
		for (const MBRelease& other : candidates)
			known = known || other.id == release.id;
		if (!known)
			candidates.push_back(release);
	}
	if (candidates.empty())
		return status == B_OK ? B_ENTRY_NOT_FOUND : status;

	for (const MBRelease& release : candidates) {
		Proposal proposal;
		BuildProposal(album, release, proposal);
		proposals.push_back(proposal);
	}
	// of equally good matches, the official and earliest edition is the likeliest
	std::stable_sort(proposals.begin(), proposals.end(), [](const Proposal& a, const Proposal& b) {
		if (a.confidence != b.confidence)
			return a.confidence > b.confidence;
		bool officialA = a.release.status == "Official", officialB = b.release.status == "Official";
		if (officialA != officialB)
			return officialA;
		return !a.release.date.IsEmpty()
			&& (b.release.date.IsEmpty() || a.release.date < b.release.date);
	});
	if (namedMissing) {
		BString& reason = proposals.front().reason;
		reason.Trim();
		if (reason.EndsWith("."))
			reason.Truncate(reason.Length() - 1);
		reason << ". The release the files name couldn't be fetched, so this one comes from a search";
	}
	return B_OK;
}
