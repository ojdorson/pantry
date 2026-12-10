#ifndef HISTORY_H
#define HISTORY_H


#include <String.h>

#include <time.h>
#include <vector>

#include "Fields.h"


// Every change Pantry makes is kept as the values it replaced, so it can be undone for
// a while. Nothing here keeps audio, so the log stays small.
struct HistoryEntry {
	BString		id;			// the file's name in the history folder
	time_t		time = 0;
	BString		kind;		// "tags", "attributes" or "move"
	BString		path;		// the file, as it is after the change
	BString		oldPath;	// for a move
	BString		summary;
	FieldSet	newTags, oldTags;	// a field is part of the change when newTags has a value
	FieldSet	newAttributes, oldAttributes;
	BString		oldSynced, oldStatus, oldReason;
	BString		oldText;	// a playlist as it was
	int32		oldConfidence = -1;
	bool		undone = false;
};

const int kKeepDays = 30;

status_t AddHistory(HistoryEntry& entry);
// Newest first.
void ListHistory(std::vector<HistoryEntry>& entries);
status_t MarkUndone(const HistoryEntry& entry);
// Deletes what is older than kKeepDays.
int32 PurgeHistory();

// Where Pantry keeps its history and work-in-progress records.
status_t PantrySettingsFolder(BString& path);


// A record of a rewrite while it's under way. If Pantry stops in the middle, the record is
// what is left, and recovery uses it to remove the half-made copy. The original file is
// untouched until the very last step, a rename.
status_t BeginJournal(const BString& path, const BString& temp, BString& id);
// Notes which history entry goes with the rewrite, so recovery can drop it if the rename never
// happened.
void JournalHistory(const BString& id, const BString& historyId);
void EndJournal(const BString& id);
// Deletes the copies left by an interrupted rewrite. Returns what it found, one line each.
std::vector<BString> RecoverJournal();


#endif
