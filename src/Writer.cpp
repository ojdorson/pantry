#include "Writer.h"

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Node.h>
#include <Path.h>
#include <Volume.h>
#include <fs_attr.h>
#include <fs_info.h>

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <vector>

#include "Attributes.h"
#include "Payload.h"
#include "TagIO.h"


#ifdef PANTRY_FAULTS
// For tests only: stops the process dead at a numbered step, as a power cut would.
static void
Fault(int step)
{
	const char* wanted = getenv("PANTRY_FAULT");
	if (wanted != NULL && atoi(wanted) == step)
		_exit(77);
}
#else
#define Fault(step)
#endif


static status_t
CopyAttributes(BNode& from, BNode& to)
{
	from.RewindAttrs();
	char name[B_ATTR_NAME_LENGTH];
	while (from.GetNextAttrName(name) == B_OK) {
		attr_info info;
		if (from.GetAttrInfo(name, &info) != B_OK)
			continue;
		std::vector<char> buffer(info.size > 0 ? info.size : 1);
		ssize_t size = from.ReadAttr(name, info.type, 0, buffer.data(), info.size);
		if (size < 0)
			return (status_t)size;
		if (to.WriteAttr(name, info.type, 0, buffer.data(), size) != size)
			return B_IO_ERROR;
	}
	return B_OK;
}


static status_t
CopyContents(const char* from, const char* to)
{
	BFile source(from, B_READ_ONLY);
	BFile target(to, B_WRITE_ONLY | B_CREATE_FILE | B_FAIL_IF_EXISTS);
	if (source.InitCheck() != B_OK)
		return source.InitCheck();
	if (target.InitCheck() != B_OK)
		return target.InitCheck();
	std::vector<char> buffer(1 << 20);
	for (;;) {
		ssize_t size = source.Read(buffer.data(), buffer.size());
		if (size < 0)
			return (status_t)size;
		if (size == 0)
			break;
		if (target.Write(buffer.data(), size) != size)
			return B_IO_ERROR;
	}
	return target.Sync();
}


// A folder for unfinished copies on the same volume as the file, but not in the folder the
// file is in: Tracker shows a file replaced inside an open folder as a stranger.
static status_t
StagingFolder(const char* path, off_t needed, BString& folder)
{
	struct stat st;
	if (stat(path, &st) != 0)
		return B_ENTRY_NOT_FOUND;

	BPath cache;
	if (find_directory(B_USER_CACHE_DIRECTORY, &cache) == B_OK) {
		struct stat cacheStat;
		if (stat(cache.Path(), &cacheStat) == 0 && cacheStat.st_dev == st.st_dev) {
			cache.Append("Pantry/staging");
			folder = cache.Path();
		}
	}
	if (folder.IsEmpty()) {
		BVolume volume(st.st_dev);
		BDirectory root;
		BPath rootPath;
		if (volume.GetRootDirectory(&root) != B_OK || rootPath.SetTo(&root, NULL) != B_OK)
			return B_ERROR;
		rootPath.Append(".pantry-staging");
		folder = rootPath.Path();
	}
	status_t status = create_directory(folder.String(), 0755);
	if (status != B_OK)
		return status;

	fs_info info;
	if (fs_stat_dev(st.st_dev, &info) == 0
		&& (off_t)info.free_blocks * info.block_size < needed + (8 << 20))
		return B_DEVICE_FULL;
	return B_OK;
}


static BString
JoinSummary(const FieldSet& tags, const FieldSet& attributes)
{
	BString summary;
	for (int i = 0; i < kShownFields; i++) {
		if (tags[i].IsEmpty() && attributes[i].IsEmpty())
			continue;
		if (!summary.IsEmpty())
			summary << ", ";
		summary << kFields[i].label;
	}
	return summary;
}


static void
RecordOld(const WriteJob& job, const TagInfo* tags, const AttributeState& attributes,
	HistoryEntry& entry)
{
	for (int i = 0; i < F_COUNT; i++) {
		entry.newTags[i] = job.tags[i];
		if (!job.tags[i].IsEmpty() && tags != NULL)
			entry.oldTags[i] = tags->values[i];
		entry.newAttributes[i] = job.attributes[i];
		if (!job.attributes[i].IsEmpty())
			entry.oldAttributes[i] = attributes.values[i];
	}
	entry.oldSynced = attributes.synced;
	entry.oldStatus = attributes.status;
	entry.oldReason = attributes.reason;
	entry.oldConfidence = attributes.confidence;
}


// What both sides hold once a job is done: the tags are the truth about the file.
static BString
SnapshotAfter(const char* path)
{
	TagInfo tags;
	if (ReadTags(path, tags) != B_OK)
		return BString();
	return Snapshot(tags.values);
}


static status_t
Apply(const WriteJob& job, const WriteOptions& options, BString& error)
{
	bool tagsNeeded = !job.extras.empty() || !job.cover.IsEmpty();
	for (int i = 0; i < F_COUNT; i++)
		tagsNeeded = tagsNeeded || !job.tags[i].IsEmpty();

	BNode original(job.path.String());
	if (original.InitCheck() != B_OK) {
		error = "the file can't be opened";
		return B_ENTRY_NOT_FOUND;
	}
	AttributeState before;
	ReadAttributes(original, before);

	HistoryEntry entry;
	entry.path = job.path;
	entry.summary = job.summary.IsEmpty() ? JoinSummary(job.tags, job.attributes) : job.summary;

	if (!tagsNeeded) {
		entry.kind = "attributes";
		RecordOld(job, NULL, before, entry);
		FieldSet changes = job.attributes;
		status_t status = WriteAttributes(original, changes, options.twins);
		if (status != B_OK) {
			error = "the attributes couldn't be written";
			return status;
		}
		BString synced = before.synced;
		if (job.setState) {
			TagInfo tags;
			synced = ReadTags(job.path.String(), tags) == B_OK ? Snapshot(tags.values)
				: before.synced;
			WriteState(original, job.status, job.confidence, job.reason, synced);
		}
		return AddHistory(entry);
	}

	TagInfo oldTags;
	if (ReadTags(job.path.String(), oldTags) != B_OK) {
		error = "the tags can't be read";
		return B_BAD_VALUE;
	}
	uint64 hashBefore;
	int64 bytesBefore;
	status_t status = PayloadHash(job.path.String(), hashBefore, bytesBefore);
	if (status != B_OK) {
		error = "this kind of file can't be checked after a rewrite, so it isn't rewritten";
		return status;
	}
	struct stat st;
	stat(job.path.String(), &st);

	BString folder;
	status = StagingFolder(job.path.String(), st.st_size, folder);
	if (status != B_OK) {
		error = status == B_DEVICE_FULL ? "there isn't room on the disk for a safe copy"
			: "no place for the safe copy";
		return status;
	}
	BString name(BPath(job.path.String()).Leaf());
	BString temp;
	BString journal;
	temp.SetToFormat("%s/%ld-%d-%s", folder.String(), (long)system_time(), (int)getpid(),
		name.String());
	status = BeginJournal(job.path, temp, journal);
	if (status != B_OK) {
		error = "the record of the change couldn't be written";
		return status;
	}
	Fault(1);

	status = CopyContents(job.path.String(), temp.String());
	if (status == B_OK) {
		BNode copy(temp.String());
		status = CopyAttributes(original, copy);
		time_t created;
		if (original.GetCreationTime(&created) == B_OK)
			copy.SetCreationTime(created);
	}
	if (status != B_OK) {
		BEntry(temp.String()).Remove();
		EndJournal(journal);
		error = "the safe copy couldn't be made";
		return status;
	}
	Fault(2);

	status = WriteTags(temp.String(), job.tags, options.id3Version, &job.extras,
		job.cover.IsEmpty() ? NULL : job.cover.String());
	if (status != B_OK) {
		BEntry(temp.String()).Remove();
		EndJournal(journal);
		error = "the tags couldn't be written";
		return status;
	}
	Fault(3);

	// attributes go on the copy too, so the one rename carries everything
	BNode copy(temp.String());
	FieldSet attributes = job.attributes;
	status = WriteAttributes(copy, attributes, options.twins);
	if (status == B_OK && job.setState)
		WriteState(copy, job.status, job.confidence, job.reason, SnapshotAfter(temp.String()));
	else if (status == B_OK && !before.synced.IsEmpty()) {
		// the snapshot says what both sides held when they agreed; it no longer holds
		WriteState(copy, before.status, before.confidence, before.reason, "");
	}

	TagInfo newTags;
	uint64 hashAfter = 0;
	int64 bytesAfter = 0;
	const char* why = NULL;
	if (status != B_OK)
		why = "the attributes couldn't be written to it";
	else if (ReadTags(temp.String(), newTags) != B_OK)
		why = "its tags couldn't be read back";
	else if (PayloadHash(temp.String(), hashAfter, bytesAfter) != B_OK || hashAfter != hashBefore
		|| bytesAfter != bytesBefore)
		why = "the sound data changed";
	else if (newTags.lengthMs != oldTags.lengthMs || newTags.sampleRate != oldTags.sampleRate
		|| newTags.channels != oldTags.channels)
		why = "its length or format changed";
	BString wrong;
	for (int i = 0; why == NULL && i < F_COUNT; i++) {
		if (job.tags[i].IsEmpty())
			continue;
		bool same;
		if (job.tags[i] == kRemove)
			same = newTags.values[i].IsEmpty();
		else if (kFields[i].kind == KIND_NUMBER || kFields[i].kind == KIND_ID)
			same = SameValue((Field)i, newTags.values[i], job.tags[i]);
		else
			same = newTags.values[i] == job.tags[i];
		if (!same) {
			wrong.SetToFormat("%s came back as \"%s\" instead of \"%s\"", kFields[i].label,
				newTags.values[i].String(), job.tags[i].String());
			why = wrong.String();
		}
	}
	if (why == NULL && !job.cover.IsEmpty() && !newTags.hasCover)
		why = "the cover art didn't stay in";
	if (why != NULL) {
		BEntry(temp.String()).Remove();
		EndJournal(journal);
		error.SetToFormat("the rewritten copy didn't check out (%s), so the original was left alone",
			why);
		return B_BAD_DATA;
	}
	Fault(4);

	// somebody else may have changed the file while it was being copied
	struct stat now;
	if (stat(job.path.String(), &now) != 0 || now.st_mtime != st.st_mtime
		|| now.st_size != st.st_size) {
		BEntry(temp.String()).Remove();
		EndJournal(journal);
		error = "the file changed while it was being rewritten, so nothing was replaced";
		return B_BUSY;
	}

	entry.kind = "tags";
	RecordOld(job, &oldTags, before, entry);
	status = AddHistory(entry);
	if (status == B_OK)
		JournalHistory(journal, entry.id);
	Fault(5);

	BEntry copyEntry(temp.String());
	status = copyEntry.Rename(job.path.String(), true);
	if (status != B_OK) {
		BEntry(temp.String()).Remove();
		BString folderOfHistory;
		EndJournal(journal);
		error = "the copy couldn't be put in place";
		return status;
	}
	Fault(6);
	EndJournal(journal);
	return B_OK;
}


status_t
ReplaceTextFile(const BString& path, const BString& text, BString& error)
{
	BNode original(path.String());
	if (original.InitCheck() != B_OK) {
		error = "the file can't be opened";
		return B_ENTRY_NOT_FOUND;
	}
	BString folder;
	status_t status = StagingFolder(path.String(), text.Length(), folder);
	if (status != B_OK) {
		error = "no place for the safe copy";
		return status;
	}
	BString temp;
	temp.SetToFormat("%s/%ld-%d-%s", folder.String(), (long)system_time(), (int)getpid(),
		BPath(path.String()).Leaf());
	{
		BFile copy(temp.String(), B_READ_WRITE | B_CREATE_FILE | B_ERASE_FILE);
		status = copy.InitCheck();
		if (status == B_OK)
			status = copy.WriteExactly(text.String(), text.Length());
		if (status == B_OK)
			status = CopyAttributes(original, copy);
		if (status == B_OK) {
			time_t created;
			if (original.GetCreationTime(&created) == B_OK)
				copy.SetCreationTime(created);
		}
	}
	if (status == B_OK)
		status = BEntry(temp.String()).Rename(path.String(), true);
	if (status != B_OK) {
		BEntry(temp.String()).Remove();
		error = "the file couldn't be replaced";
	}
	return status;
}


status_t
UndoEntry(const HistoryEntry& entry, const WriteOptions& options, BString& error)
{
	if (entry.kind == "move") {
		BString moveError;
		BString from = entry.path;
		status_t status = B_OK;
		BEntry target(entry.oldPath.String());
		if (target.Exists()) {
			error = "something is already at the old place";
			return B_FILE_EXISTS;
		}
		BEntry current(from.String());
		if (!current.Exists()) {
			error = "the file is no longer where it was moved to";
			return B_ENTRY_NOT_FOUND;
		}
		BPath parent(entry.oldPath.String());
		parent.GetParent(&parent);
		create_directory(parent.Path(), 0755);
		status = current.Rename(entry.oldPath.String(), false);
		if (status != B_OK)
			error = "the file couldn't be moved back";
		return status;
	}

	if (entry.kind == "playlist")
		return ReplaceTextFile(entry.path, entry.oldText, error);

	WriteJob job;
	job.path = entry.path;
	job.summary = "undo";
	for (int i = 0; i < F_COUNT; i++) {
		if (!entry.newTags[i].IsEmpty())
			job.tags[i] = entry.oldTags[i].IsEmpty() ? BString(kRemove) : entry.oldTags[i];
		if (!entry.newAttributes[i].IsEmpty())
			job.attributes[i] = entry.oldAttributes[i].IsEmpty() ? BString(kRemove)
				: entry.oldAttributes[i];
	}
	status_t status = ApplyJob(job, options, error);
	if (status != B_OK)
		return status;
	// the file's own state goes back as it was, too
	BNode node(entry.path.String());
	WriteState(node, entry.oldStatus, entry.oldConfidence, entry.oldReason, entry.oldSynced);
	return B_OK;
}


status_t
MoveFile(const BString& from, const BString& to, BString& error)
{
	BEntry source(from.String());
	if (!source.Exists()) {
		error = "the file is gone";
		return B_ENTRY_NOT_FOUND;
	}
	if (BEntry(to.String()).Exists()) {
		error = "something is already there";
		return B_FILE_EXISTS;
	}
	BPath parent(to.String());
	parent.GetParent(&parent);
	status_t status = create_directory(parent.Path(), 0755);
	if (status != B_OK) {
		error = "the folder couldn't be made";
		return status;
	}
	status = source.Rename(to.String(), false);
	if (status != B_OK) {
		error = status == B_CROSS_DEVICE_LINK ? "it would have to move to another disk"
			: "the file couldn't be moved";
		return status;
	}
	HistoryEntry entry;
	entry.kind = "move";
	entry.path = to;
	entry.oldPath = from;
	entry.summary = "moved";
	return AddHistory(entry);
}


status_t
ApplyJob(const WriteJob& job, const WriteOptions& options, BString& error)
{
	// the temporary copy is renamed over the file, so the path has to name it fully
	BPath path(job.path.String(), NULL, true);
	if (path.InitCheck() != B_OK) {
		error = "the file can't be opened";
		return B_ENTRY_NOT_FOUND;
	}
	WriteJob resolved = job;
	resolved.path = path.Path();
	return Apply(resolved, options, error);
}
