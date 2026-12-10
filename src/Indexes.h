#ifndef INDEXES_H
#define INDEXES_H


#include <Messenger.h>
#include <String.h>

#include <atomic>
#include <vector>


struct MusicIndex {
	const char*	attribute;
	uint32		type;
	bool		standard;	// Haiku creates these on a new boot volume
	bool		written;	// ripped files carry this attribute
	bool		twin;		// other prefix of an attribute above; always made, not listed
};


extern const MusicIndex kMusicIndexes[];
extern const int32 kMusicIndexCount;
// the most a window needs room for; Indexes.cpp checks the list stays within it
const int32 kMaxMusicIndexes = 32;


enum IndexState {
	INDEX_MISSING,
	INDEX_PRESENT,
	INDEX_OTHER_TYPE
};


// Whether the volume can hold indexes at all, and accept new ones.
bool VolumeSupportsQueries(dev_t device);
IndexState StateOf(dev_t device, const MusicIndex& index);
// Standard indexes the volume lacks.
std::vector<const MusicIndex*> MissingStandardIndexes(dev_t device);
status_t AddIndex(dev_t device, const MusicIndex& index);


struct ReindexResult {
	int32	files = 0;
	int32	attributes = 0;
	int32	otherType = 0;	// attribute type doesn't match the index
	int32	failed = 0;
	BString	firstFailure;
};


const uint32 kMsgReindexProgress = 'rxPr';	// "files" int32

// Adds the files below a folder to the music indexes their volume has. Other
// volumes mounted inside it and symbolic links are left alone. Cancelling takes
// effect between files.
ReindexResult Reindex(const char* folder, const BMessenger& progress,
	const std::atomic<bool>& cancel);


#endif
