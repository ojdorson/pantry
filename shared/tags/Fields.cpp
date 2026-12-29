#include "Fields.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


const FieldInfo kFields[F_COUNT] = {
	{ "Title", "TITLE", "Media:Title", "Audio:Title", KIND_TEXT },
	{ "Artist", "ARTIST", "Audio:Artist", "Media:Artist", KIND_TEXT },
	{ "Album", "ALBUM", "Audio:Album", "Media:Album", KIND_TEXT },
	{ "Album artist", "ALBUMARTIST", "Audio:AlbumArtist", "Media:AlbumArtist", KIND_TEXT },
	{ "Composer", "COMPOSER", "Audio:Composer", "Media:Composer", KIND_TEXT },
	{ "Genre", "GENRE", "Media:Genre", "Audio:Genre", KIND_TEXT },
	{ "Comment", "COMMENT", "Media:Comment", "Audio:Comment", KIND_TEXT },
	{ "Year", "DATE", "Media:Year", "Audio:Year", KIND_NUMBER },
	{ "Track", "TRACKNUMBER", "Audio:Track", "Media:Track", KIND_NUMBER },
	{ "Disc", "DISCNUMBER", "Audio:Disc", "Media:Disc", KIND_NUMBER },
	{ "ISRC", "ISRC", "Audio:ISRC", NULL, KIND_TEXT },
	{ "Release date", "RELEASEDATE", "Audio:ReleaseDate", NULL, KIND_TEXT },
	{ "MusicBrainz release", "MUSICBRAINZ_ALBUMID", "MusicBrainz:ReleaseID", NULL, KIND_ID },
	{ "MusicBrainz release group", "MUSICBRAINZ_RELEASEGROUPID", "MusicBrainz:ReleaseGroupID",
		NULL, KIND_ID },
	{ "MusicBrainz recording", "MUSICBRAINZ_TRACKID", "MusicBrainz:RecordingID", NULL, KIND_ID },
	{ "MusicBrainz track", "MUSICBRAINZ_RELEASETRACKID", "MusicBrainz:TrackID", NULL, KIND_ID },
	{ "MusicBrainz artist", "MUSICBRAINZ_ARTISTID", "MusicBrainz:ArtistID", NULL, KIND_ID },
	{ "MusicBrainz album artist", "MUSICBRAINZ_ALBUMARTISTID", "MusicBrainz:AlbumArtistID",
		NULL, KIND_ID },
	{ "Discogs release", "DISCOGS_RELEASE_ID", "Discogs:ReleaseID", NULL, KIND_TEXT },
	{ "Discogs master", "DISCOGS_MASTER_ID", "Discogs:MasterID", NULL, KIND_TEXT },
	{ "Match source", "PANTRY_MATCHSOURCE", "Pantry:MatchSource", NULL, KIND_TEXT }
};

const char* const kRemove = "\x1f";


BString
LeadingNumber(const BString& value)
{
	const char* text = value.String();
	while (*text == ' ')
		text++;
	if (*text < '0' || *text > '9')
		return BString();
	BString number;
	number << (int32)strtol(text, NULL, 10);
	return number;
}


BString
Normalize(Field field, const BString& value)
{
	BString trimmed(value);
	trimmed.Trim();
	switch (kFields[field].kind) {
		case KIND_NUMBER:
		{
			if (field == F_YEAR) {
				// the year of "1989-08-23", but not the number of a longer digit run
				BString year;
				trimmed.CopyInto(year, 0, 4);
				return year.Length() == 4 ? LeadingNumber(year) : LeadingNumber(trimmed);
			}
			return LeadingNumber(trimmed);
		}
		case KIND_ID:
			trimmed.ToLower();
			return trimmed;
		default:
			return trimmed;
	}
}


BString
PlainPunctuation(BString text)
{
	static const struct {
		const char* plain;
		const char* fancy;
	} kPunctuation[] = {
		{ "-", "‐ ‑ ‒ – — ― −" },
		{ "'", "‘ ’ ‚ ‛ ′ ʼ ´ ‹ ›" },
		{ "\"", "“ ” „ ‟ ″ « »" },
		{ "...", "…" },
		{ "/", "⁄ ∕" },
	};
	for (const auto& group : kPunctuation) {
		BString list(group.fancy);
		int32 start = 0;
		while (start < list.Length()) {
			int32 end = list.FindFirst(' ', start);
			if (end < 0)
				end = list.Length();
			BString fancy;
			list.CopyInto(fancy, start, end - start);
			text.ReplaceAll(fancy.String(), group.plain);
			start = end + 1;
		}
	}
	return text;
}


bool
SameValue(Field field, const BString& a, const BString& b)
{
	BString x = Normalize(field, a), y = Normalize(field, b);
	if (x == y)
		return true;
	// CD Masher keeps MusicBrainz's curly quotes in some formats and plain ones in others;
	// the same words are not a difference
	return kFields[field].kind == KIND_TEXT && PlainPunctuation(x) == PlainPunctuation(y);
}


static uint32
Hash(const BString& text)
{
	uint32 hash = 2166136261u;
	for (const char* c = text.String(); *c != '\0'; c++) {
		hash ^= (uint8)*c;
		hash *= 16777619u;
	}
	return hash;
}


BString
Snapshot(const FieldSet& values)
{
	BString snapshot;
	for (int i = 0; i < F_COUNT; i++) {
		if (i > 0)
			snapshot << ",";
		BString normal = Normalize((Field)i, values[i]);
		if (normal.IsEmpty())
			snapshot << "-";
		else {
			char hex[16];
			snprintf(hex, sizeof(hex), "%08x", (unsigned)Hash(normal));
			snapshot << hex;
		}
	}
	return snapshot;
}


bool
SnapshotHolds(const BString& snapshot, Field field, const BString& value)
{
	int32 start = 0;
	for (int i = 0; i < field; i++) {
		start = snapshot.FindFirst(',', start);
		if (start < 0)
			return false;
		start++;
	}
	BString part;
	int32 end = snapshot.FindFirst(',', start);
	snapshot.CopyInto(part, start, end < 0 ? snapshot.Length() - start : end - start);

	BString normal = Normalize(field, value);
	if (normal.IsEmpty())
		return part == "-";
	char hex[16];
	snprintf(hex, sizeof(hex), "%08x", (unsigned)Hash(normal));
	return part == hex;
}
