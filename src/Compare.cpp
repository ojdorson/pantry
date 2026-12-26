#include "Compare.h"

#include <Catalog.h>

#include <map>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Compare"


// What most tracks say, and whether some say something else.
static BString
Common(const Album& album, Field field)
{
	std::map<BString, int> counts;
	for (const Track& track : album.tracks) {
		if (track.readable && !track.tags.values[field].IsEmpty())
			counts[track.tags.values[field]]++;
	}
	BString best;
	int bestCount = 0;
	for (const auto& entry : counts) {
		if (entry.second > bestCount) {
			best = entry.first;
			bestCount = entry.second;
		}
	}
	if (counts.size() > 1)
		best << B_TRANSLATE(" (varies)");
	return best;
}


static void
AddAlbumRow(std::vector<FieldRow>& rows, const char* label, const BString& now,
	const BString& proposed, bool haveProposal, Field field)
{
	FieldRow row;
	row.label = label;
	row.tag = now;
	row.proposed = haveProposal ? proposed : BString();
	BString plain(now);
	plain.ReplaceLast(B_TRANSLATE(" (varies)"), "");
	row.changed = haveProposal && !proposed.IsEmpty()
		&& (!SameValue(field, plain, proposed) || now != plain);
	row.writes = row.changed;
	rows.push_back(row);
}


void
AlbumRows(const Album& album, const Proposal* proposal, std::vector<FieldRow>& rows)
{
	bool have = proposal != NULL;
	const MBRelease* release = have ? &proposal->release : NULL;

	AddAlbumRow(rows, kFields[F_ALBUM].label, Common(album, F_ALBUM),
		have ? release->title : BString(), have, F_ALBUM);
	AddAlbumRow(rows, kFields[F_ALBUMARTIST].label, Common(album, F_ALBUMARTIST),
		have ? release->artist : BString(), have, F_ALBUMARTIST);
	BString year;
	if (have) {
		const BString& source
			= release->originalDate.Length() >= 4 ? release->originalDate : release->date;
		if (source.Length() >= 4)
			source.CopyInto(year, 0, 4);
	}
	AddAlbumRow(rows, kFields[F_YEAR].label, Common(album, F_YEAR), year, have, F_YEAR);
	AddAlbumRow(rows, kFields[F_RELEASEDATE].label, Common(album, F_RELEASEDATE),
		have ? release->date : BString(), have, F_RELEASEDATE);

	BString count, discs, onRelease, onDiscs;
	int32 discCount = 1;
	for (const Track& track : album.tracks)
		discCount = std::max(discCount, DiscOf(track));
	count << (int32)album.tracks.size();
	discs << discCount;
	if (have) {
		onRelease << (int32)release->tracks.size();
		onDiscs << release->discCount;
	}
	AddAlbumRow(rows, B_TRANSLATE("Tracks"), count, onRelease, have, F_TRACK);
	AddAlbumRow(rows, B_TRANSLATE("Discs"), discs, onDiscs, have, F_DISC);
	if (have && release->source == "Discogs") {
		AddAlbumRow(rows, kFields[F_DISCOGS_RELEASE].label, Common(album, F_DISCOGS_RELEASE),
			release->id, have, F_DISCOGS_RELEASE);
		AddAlbumRow(rows, kFields[F_DISCOGS_MASTER].label, Common(album, F_DISCOGS_MASTER),
			release->masterID, have, F_DISCOGS_MASTER);
		return;
	}
	AddAlbumRow(rows, kFields[F_MB_RELEASE].label, Common(album, F_MB_RELEASE),
		have ? release->id : BString(), have, F_MB_RELEASE);
	AddAlbumRow(rows, kFields[F_MB_RELEASEGROUP].label, Common(album, F_MB_RELEASEGROUP),
		have ? release->groupID : BString(), have, F_MB_RELEASEGROUP);
}


void
TrackRows(const Track& track, const FieldSet* proposed, std::vector<FieldRow>& rows)
{
	for (int f = 0; f < F_COUNT; f++) {
		const BString& tag = track.tags.values[f];
		const BString& attribute = track.attributes.values[f];
		BString wanted = proposed != NULL ? (*proposed)[f] : BString();
		if (tag.IsEmpty() && attribute.IsEmpty() && wanted.IsEmpty())
			continue;
		FieldRow row;
		row.label = kFields[f].label;
		row.tag = tag;
		row.attribute = attribute;
		row.changed = !wanted.IsEmpty() && !SameValue((Field)f, wanted, tag);
		row.writes = row.changed
			|| (!wanted.IsEmpty() && !SameValue((Field)f, wanted, attribute));
		// the proposed column is what the file would hold afterwards: a match that knows
		// nothing about a field leaves it as it is
		row.proposed = proposed != NULL ? (wanted.IsEmpty() ? tag : wanted) : BString();
		rows.push_back(row);
	}
}
