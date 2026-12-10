#ifndef WRITER_H
#define WRITER_H


#include <String.h>

#include <utility>
#include <vector>

#include "Fields.h"
#include "History.h"


struct WriteOptions {
	bool	twins = true;		// write both the Audio: and the Media: name
	int32	id3Version = 3;		// for an MP3 that has no ID3v2 yet
};

struct WriteJob {
	BString		path;
	FieldSet	tags;			// values to write into the file; kRemove removes
	FieldSet	attributes;		// values to write as attributes
	std::vector<std::pair<BString, BString>>	extras;	// other tags to set, by tag name
	BString		cover;			// an image to embed as the front cover
	BString		summary;
	bool		setState = false;
	BString		status;			// Pantry:Status when setState
	BString		reason;
	int32		confidence = -1;
};

// Applies a job. When tags are involved the file is rewritten the careful way: a copy in
// another folder on the same volume is changed, its sound is compared with the original's,
// and only then is it renamed over the original, which BFS does in one step. A stop at any
// moment leaves either the old file or the new one. Attributes and the sound are kept, and
// the change is logged for undoing.
status_t ApplyJob(const WriteJob& job, const WriteOptions& options, BString& error);

// Puts back what an entry replaced. The file must still be where it was.
status_t UndoEntry(const HistoryEntry& entry, const WriteOptions& options, BString& error);

// Replaces the text of a small text file the same careful way: a copy in another folder on
// the same volume is made, with the file's attributes, and renamed over it.
status_t ReplaceTextFile(const BString& path, const BString& text, BString& error);
// Moves a file to a new path on the same volume, and logs it.
status_t MoveFile(const BString& from, const BString& to, BString& error);


#endif
