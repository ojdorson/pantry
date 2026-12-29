#ifndef TAG_IO_H
#define TAG_IO_H


#include <String.h>

#include <utility>
#include <vector>

#include "Fields.h"


// What the tags inside an audio file say, and what the file is.
struct TagInfo {
	FieldSet	values;
	BString		format;			// "MP3", "FLAC", "M4A (AAC)", ...
	int32		id3Version = 0;	// 3 or 4 for an MP3 with ID3v2, else 0
	int32		lengthMs = 0;
	int32		bitrate = 0;	// kbit/s
	int32		sampleRate = 0;
	int32		channels = 0;
	bool		hasCover = false;
	bool		hasReplayGain = false;
	BString		trackGain, trackPeak, albumGain, albumPeak;	// ReplayGain tags, as written
};

// Whether the name says it's a format Pantry reads tags from.
bool IsAudioFile(const char* name);

status_t ReadTags(const char* path, TagInfo& info);

// Saves the first picture inside the file to a new file in the cache and gives its path.
// B_ENTRY_NOT_FOUND if there is none.
status_t ReadCover(const char* path, BString& imagePath);

// Changes the tags of the file at path: every field with a value in "changes" is set,
// kRemove takes it away. Covers and tags Pantry doesn't know are left as they are. An
// MP3 keeps its ID3v2 version; one without ID3v2 gets "newVersion" (3 or 4).
status_t WriteTags(const char* path, const FieldSet& changes, int32 newVersion,
	const std::vector<std::pair<BString, BString>>* extras = NULL, const char* cover = NULL);


#endif
