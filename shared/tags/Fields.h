#ifndef FIELDS_H
#define FIELDS_H


#include <String.h>

#include <array>


// What Pantry keeps in agreement between the tags inside a file and its Haiku
// attributes. The order matters: it is the order in snapshots and in the windows.
enum Field {
	F_TITLE,
	F_ARTIST,
	F_ALBUM,
	F_ALBUMARTIST,
	F_COMPOSER,
	F_GENRE,
	F_COMMENT,
	F_YEAR,
	F_TRACK,
	F_DISC,
	F_ISRC,
	F_RELEASEDATE,
	F_MB_RELEASE,
	F_MB_RELEASEGROUP,
	F_MB_RECORDING,
	F_MB_TRACK,
	F_MB_ARTIST,
	F_MB_ALBUMARTIST,
	F_DISCOGS_RELEASE,
	F_DISCOGS_MASTER,
	F_MATCH_SOURCE,		// which database a match came from; written by Pantry
	F_COUNT
};

enum FieldKind {
	KIND_TEXT,
	KIND_NUMBER,	// an int32 attribute; a tag may write it as "3/12" or "1989-08-23"
	KIND_ID			// a MusicBrainz UUID
};

struct FieldInfo {
	const char*	label;
	const char*	tag;		// TagLib's property name
	const char*	attribute;
	const char*	twin;		// the other prefix of the same fact, or NULL
	FieldKind	kind;
};

extern const FieldInfo kFields[F_COUNT];

// Fields people edit and see; the rest are identifiers.
const int kShownFields = F_RELEASEDATE + 1;

// An empty string means the file has no value. In a set of changes, kRemove asks for the
// value to be taken away.
typedef std::array<BString, F_COUNT> FieldSet;
extern const char* const kRemove;

// Whether two values say the same thing: numbers by number, a year against a full date
// by its year, text as it is apart from surrounding space.
// The punctuation MusicBrainz types fancily, as plain characters: files are named and
// searched with the plain ones.
BString PlainPunctuation(BString text);

bool SameValue(Field field, const BString& a, const BString& b);

// The number a value starts with ("3/12" gives 3), or an empty string.
BString LeadingNumber(const BString& value);

// What a tag holds, reduced to what the attribute keeps.
BString Normalize(Field field, const BString& value);

// A short fingerprint of a value, so a snapshot can say what the two sides held when
// they last agreed without keeping the text.
BString Snapshot(const FieldSet& values);
bool SnapshotHolds(const BString& snapshot, Field field, const BString& value);


#endif
