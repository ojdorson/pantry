#include "Indexes.h"

#include <Directory.h>
#include <Entry.h>
#include <Message.h>
#include <Node.h>
#include <OS.h>
#include <Path.h>
#include <TypeConstants.h>
#include <fs_attr.h>
#include <fs_index.h>
#include <fs_info.h>

#include <errno.h>
#include <string.h>
#include <sys/stat.h>


const MusicIndex kMusicIndexes[] = {
	{ "Audio:Artist", B_STRING_TYPE, true, true },
	{ "Audio:Album", B_STRING_TYPE, true, true },
	{ "Media:Title", B_STRING_TYPE, true, true },
	{ "Media:Genre", B_STRING_TYPE, true, true },
	{ "Media:Year", B_INT32_TYPE, true, true },
	{ "Media:Rating", B_INT32_TYPE, true, false },
	{ "Audio:AlbumArtist", B_STRING_TYPE, false, true },
	{ "Audio:Composer", B_STRING_TYPE, false, true },
	{ "Audio:Track", B_INT32_TYPE, false, true },
	{ "Audio:Disc", B_INT32_TYPE, false, true },
	{ "Media:Artist", B_STRING_TYPE, true, true, true },
	{ "Media:Album", B_STRING_TYPE, true, true, true },
	{ "Audio:Title", B_STRING_TYPE, true, true, true },
	{ "Audio:Genre", B_STRING_TYPE, true, true, true },
	{ "Audio:Year", B_INT32_TYPE, true, true, true },
	{ "Media:AlbumArtist", B_STRING_TYPE, true, true, true },
	{ "Media:Composer", B_STRING_TYPE, true, true, true },
	{ "Media:Track", B_INT32_TYPE, true, true, true },
	{ "Media:Disc", B_INT32_TYPE, true, true, true },
	{ "MusicBrainz:ReleaseID", B_STRING_TYPE, false, true },
	{ "MusicBrainz:RecordingID", B_STRING_TYPE, false, true },
	{ "Pantry:Status", B_STRING_TYPE, false, true },
	{ "Pantry:Confidence", B_INT32_TYPE, false, true }
};
const int32 kMusicIndexCount = sizeof(kMusicIndexes) / sizeof(kMusicIndexes[0]);
static_assert(sizeof(kMusicIndexes) / sizeof(kMusicIndexes[0]) <= kMaxMusicIndexes,
	"too many music indexes for the Library window");


bool
VolumeSupportsQueries(dev_t device)
{
	fs_info info;
	return fs_stat_dev(device, &info) == 0 && (info.flags & B_FS_HAS_QUERY) != 0
		&& (info.flags & B_FS_IS_READONLY) == 0;
}


IndexState
StateOf(dev_t device, const MusicIndex& index)
{
	index_info info;
	if (fs_stat_index(device, index.attribute, &info) != 0)
		return INDEX_MISSING;
	return info.type == index.type ? INDEX_PRESENT : INDEX_OTHER_TYPE;
}


std::vector<const MusicIndex*>
MissingStandardIndexes(dev_t device)
{
	std::vector<const MusicIndex*> missing;
	for (const MusicIndex& index : kMusicIndexes) {
		if (index.standard && StateOf(device, index) == INDEX_MISSING)
			missing.push_back(&index);
	}
	return missing;
}


status_t
AddIndex(dev_t device, const MusicIndex& index)
{
	if (fs_create_index(device, index.attribute, index.type, 0) != 0 && errno != B_FILE_EXISTS)
		return errno;
	return B_OK;
}


// BFS only indexes an attribute when it is written after the index exists, and
// ignores a write that changes nothing. Haiku's reindex removes and rewrites
// each attribute; changing a byte and putting it back means the attribute never
// goes missing.
static status_t
Touch(BNode& node, const char* name, const attr_info& info)
{
	std::vector<uint8> value(info.size);
	if (node.ReadAttr(name, info.type, 0, value.data(), value.size()) != (ssize_t)info.size)
		return B_IO_ERROR;

	std::vector<uint8> changed(value);
	changed[0] ^= 1;
	ssize_t written = node.WriteAttr(name, info.type, 0, changed.data(), changed.size());
	if (written != (ssize_t)changed.size())
		changed.clear();

	for (int attempt = 0; attempt < 3; attempt++) {
		if (node.WriteAttr(name, info.type, 0, value.data(), value.size())
				== (ssize_t)value.size())
			return changed.empty() ? B_IO_ERROR : B_OK;
		snooze(100000);
	}
	return B_IO_ERROR;
}


static void
ReindexEntry(const BEntry& entry, dev_t device, const std::vector<const MusicIndex*>& indexes,
	const BMessenger& progress, const std::atomic<bool>& cancel, ReindexResult& result)
{
	struct stat st;
	if (cancel || entry.GetStat(&st) != B_OK || st.st_dev != device)
		return;

	if (S_ISDIR(st.st_mode)) {
		BDirectory directory(&entry);
		BEntry child;
		while (!cancel && directory.GetNextEntry(&child, false) == B_OK)
			ReindexEntry(child, device, indexes, progress, cancel, result);
		return;
	}
	if (!S_ISREG(st.st_mode))
		return;

	BNode node(&entry);
	if (node.InitCheck() != B_OK)
		return;
	for (const MusicIndex* index : indexes) {
		attr_info info;
		if (node.GetAttrInfo(index->attribute, &info) != B_OK || info.size <= 0)
			continue;
		if (info.type != index->type) {
			result.otherType++;
			continue;
		}
		status_t status = Touch(node, index->attribute, info);
		if (status == B_OK)
			result.attributes++;
		else {
			if (result.failed++ == 0) {
				BPath path(&entry);
				result.firstFailure << path.Path() << " (" << index->attribute << ")";
			}
		}
	}

	if (++result.files % 25 == 0) {
		BMessage message(kMsgReindexProgress);
		message.AddInt32("files", result.files);
		// never wait on a busy window
		progress.SendMessage(&message, (BHandler*)NULL, 0);
	}
}


ReindexResult
Reindex(const char* folder, const BMessenger& progress, const std::atomic<bool>& cancel)
{
	ReindexResult result;
	BEntry entry(folder, true);
	struct stat st;
	if (entry.GetStat(&st) != B_OK)
		return result;

	std::vector<const MusicIndex*> indexes;
	for (const MusicIndex& index : kMusicIndexes) {
		if (StateOf(st.st_dev, index) == INDEX_PRESENT)
			indexes.push_back(&index);
	}
	if (!indexes.empty())
		ReindexEntry(entry, st.st_dev, indexes, progress, cancel, result);
	return result;
}
