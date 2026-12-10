#include "History.h"

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Path.h>

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <algorithm>


status_t
PantrySettingsFolder(BString& result)
{
	BPath path;
	status_t status = find_directory(B_USER_SETTINGS_DIRECTORY, &path);
	if (status == B_OK)
		status = path.Append("Pantry");
#ifdef PANTRY_FAULTS
	// tests keep their records apart from the real ones
	if (getenv("PANTRY_SETTINGS") != NULL)
		status = path.SetTo(getenv("PANTRY_SETTINGS"));
#endif
	if (status == B_OK)
		status = create_directory(path.Path(), 0755);
	if (status == B_OK)
		result = path.Path();
	return status;
}


static status_t
SubFolder(const char* name, BString& result)
{
	BString base;
	status_t status = PantrySettingsFolder(base);
	if (status != B_OK)
		return status;
	result = base;
	result << "/" << name;
	return create_directory(result.String(), 0755);
}


static void
PutFields(BMessage& message, const char* prefix, const FieldSet& fields)
{
	for (int i = 0; i < F_COUNT; i++) {
		if (!fields[i].IsEmpty()) {
			BString name;
			name.SetToFormat("%s%d", prefix, i);
			message.AddString(name.String(), fields[i]);
		}
	}
}


static void
GetFields(const BMessage& message, const char* prefix, FieldSet& fields)
{
	for (int i = 0; i < F_COUNT; i++) {
		BString name;
		name.SetToFormat("%s%d", prefix, i);
		fields[i] = message.GetString(name.String(), "");
	}
}


status_t
AddHistory(HistoryEntry& entry)
{
	BString folder;
	status_t status = SubFolder("history", folder);
	if (status != B_OK)
		return status;

	static int32 sCounter = 0;
	if (entry.time == 0)
		entry.time = time(NULL);
	entry.id.SetToFormat("%ld-%d-%d", (long)entry.time, (int)getpid(), (int)atomic_add(&sCounter, 1));

	BMessage message('hist');
	message.AddInt64("time", entry.time);
	message.AddString("kind", entry.kind);
	message.AddString("path", entry.path);
	message.AddString("oldPath", entry.oldPath);
	message.AddString("summary", entry.summary);
	message.AddString("oldSynced", entry.oldSynced);
	message.AddString("oldStatus", entry.oldStatus);
	message.AddString("oldReason", entry.oldReason);
	message.AddString("oldText", entry.oldText);
	message.AddInt32("oldConfidence", entry.oldConfidence);
	message.AddBool("undone", entry.undone);
	PutFields(message, "nt", entry.newTags);
	PutFields(message, "ot", entry.oldTags);
	PutFields(message, "na", entry.newAttributes);
	PutFields(message, "oa", entry.oldAttributes);

	BString path(folder);
	path << "/" << entry.id;
	BFile file(path.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status = file.InitCheck();
	if (status == B_OK)
		status = message.Flatten(&file);
	return status;
}


static bool
LoadEntry(const BString& folder, const char* name, HistoryEntry& entry)
{
	BString path(folder);
	path << "/" << name;
	BFile file(path.String(), B_READ_ONLY);
	BMessage message;
	if (file.InitCheck() != B_OK || message.Unflatten(&file) != B_OK || message.what != 'hist')
		return false;

	entry.id = name;
	entry.time = message.GetInt64("time", 0);
	entry.kind = message.GetString("kind", "");
	entry.path = message.GetString("path", "");
	entry.oldPath = message.GetString("oldPath", "");
	entry.summary = message.GetString("summary", "");
	entry.oldSynced = message.GetString("oldSynced", "");
	entry.oldStatus = message.GetString("oldStatus", "");
	entry.oldReason = message.GetString("oldReason", "");
	entry.oldText = message.GetString("oldText", "");
	entry.oldConfidence = message.GetInt32("oldConfidence", -1);
	entry.undone = message.GetBool("undone", false);
	GetFields(message, "nt", entry.newTags);
	GetFields(message, "ot", entry.oldTags);
	GetFields(message, "na", entry.newAttributes);
	GetFields(message, "oa", entry.oldAttributes);
	return true;
}


void
ListHistory(std::vector<HistoryEntry>& entries)
{
	entries.clear();
	BString folder;
	if (SubFolder("history", folder) != B_OK)
		return;
	BDirectory directory(folder.String());
	BEntry item;
	while (directory.GetNextEntry(&item) == B_OK) {
		char name[B_FILE_NAME_LENGTH];
		HistoryEntry entry;
		if (item.GetName(name) == B_OK && LoadEntry(folder, name, entry))
			entries.push_back(entry);
	}
	std::sort(entries.begin(), entries.end(), [](const HistoryEntry& a, const HistoryEntry& b) {
		return a.time != b.time ? a.time > b.time : a.id > b.id;
	});
}


status_t
MarkUndone(const HistoryEntry& entry)
{
	BString folder;
	status_t status = SubFolder("history", folder);
	if (status != B_OK)
		return status;
	BString path(folder);
	path << "/" << entry.id;
	BFile file(path.String(), B_READ_WRITE);
	BMessage message;
	if (file.InitCheck() != B_OK || message.Unflatten(&file) != B_OK)
		return B_ERROR;
	message.ReplaceBool("undone", true);
	file.SetSize(0);
	file.Seek(0, SEEK_SET);
	return message.Flatten(&file);
}


int32
PurgeHistory()
{
	BString folder;
	if (SubFolder("history", folder) != B_OK)
		return 0;
	time_t oldest = time(NULL) - kKeepDays * 24 * 3600;
	int32 removed = 0;
	BDirectory directory(folder.String());
	BEntry item;
	while (directory.GetNextEntry(&item) == B_OK) {
		char name[B_FILE_NAME_LENGTH];
		HistoryEntry entry;
		if (item.GetName(name) == B_OK && LoadEntry(folder, name, entry)
				&& entry.time < oldest && item.Remove() == B_OK)
			removed++;
	}
	return removed;
}


status_t
BeginJournal(const BString& path, const BString& temp, BString& id)
{
	BString folder;
	status_t status = SubFolder("journal", folder);
	if (status != B_OK)
		return status;
	static int32 sCounter = 0;
	id.SetToFormat("%ld-%d-%d", (long)time(NULL), (int)getpid(), (int)atomic_add(&sCounter, 1));

	BMessage message('jrnl');
	message.AddString("path", path);
	message.AddString("temp", temp);
	BString file(folder);
	file << "/" << id;
	BFile record(file.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status = record.InitCheck();
	if (status == B_OK)
		status = message.Flatten(&record);
	return status;
}


void
JournalHistory(const BString& id, const BString& historyId)
{
	BString folder;
	if (SubFolder("journal", folder) != B_OK)
		return;
	folder << "/" << id;
	BFile record(folder.String(), B_READ_WRITE);
	BMessage message;
	if (record.InitCheck() != B_OK || message.Unflatten(&record) != B_OK)
		return;
	message.RemoveName("history");
	message.AddString("history", historyId);
	record.SetSize(0);
	record.Seek(0, SEEK_SET);
	message.Flatten(&record);
}


void
EndJournal(const BString& id)
{
	BString folder;
	if (SubFolder("journal", folder) != B_OK)
		return;
	folder << "/" << id;
	BEntry(folder.String()).Remove();
}


std::vector<BString>
RecoverJournal()
{
	std::vector<BString> report;
	BString folder;
	if (SubFolder("journal", folder) != B_OK)
		return report;
	BDirectory directory(folder.String());
	BEntry item;
	while (directory.GetNextEntry(&item) == B_OK) {
		char name[B_FILE_NAME_LENGTH];
		if (item.GetName(name) != B_OK)
			continue;
		BString path(folder);
		path << "/" << name;
		BFile file(path.String(), B_READ_ONLY);
		BMessage message;
		if (file.InitCheck() == B_OK && message.Unflatten(&file) == B_OK) {
			BString temp = message.GetString("temp", "");
			BEntry copy(temp.String());
			BString line;
			line << message.GetString("path", "") << ": ";
			if (!temp.IsEmpty() && copy.Exists()) {
				// the rename never happened, so the file is as it was
				copy.Remove();
				BString history = message.GetString("history", "");
				if (!history.IsEmpty()) {
					BString entry;
					if (SubFolder("history", entry) == B_OK) {
						entry << "/" << history;
						BEntry(entry.String()).Remove();
					}
				}
				line << "an interrupted change was dropped and its unfinished copy deleted; "
					"the file was not changed";
			} else
				line << "an interrupted change left nothing to clean up";
			report.push_back(line);
		}
		item.Remove();
	}
	return report;
}
