#include "Layout.h"

#include <Directory.h>
#include <Entry.h>
#include <Node.h>
#include <Path.h>
#include <fs_attr.h>

#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include <algorithm>
#include <vector>


// Tracker ignores columns and view settings on a folder without a window frame:
// it takes that to mean no layout was saved, and replaces them with its default.
static const char* kLayoutAttributes[] = {
	"_trk/windframe", "_trk/columns_le", "_trk/viewstate_le"
};


status_t
ReadLayout(const char* folder, BMessage& layout)
{
	BNode node(folder);
	if (node.InitCheck() != B_OK)
		return node.InitCheck();

	layout.MakeEmpty();
	for (const char* name : kLayoutAttributes) {
		attr_info info;
		if (node.GetAttrInfo(name, &info) != B_OK || info.size <= 0 || info.size > 65536)
			return B_ENTRY_NOT_FOUND;
		std::vector<char> data(info.size);
		if (node.ReadAttr(name, info.type, 0, data.data(), data.size()) != (ssize_t)info.size)
			return B_IO_ERROR;
		layout.AddString("name", name);
		layout.AddInt32("type", info.type);
		layout.AddData("data", B_RAW_TYPE, data.data(), data.size(), false);
	}
	return B_OK;
}


bool
HasLayout(const char* folder)
{
	attr_info info;
	return BNode(folder).GetAttrInfo(kLayoutAttributes[0], &info) == B_OK;
}


static bool
IsAudioName(const char* name)
{
	const char* dot = strrchr(name, '.');
	if (dot == NULL || name[0] == '.')
		return false;
	for (const char* extension : { ".mp3", ".flac", ".m4a", ".ogg", ".opus", ".wav",
			".aif", ".aiff" }) {
		if (strcasecmp(dot, extension) == 0)
			return true;
	}
	return false;
}


bool
HoldsAudio(const char* folder)
{
	BDirectory directory(folder);
	BEntry entry;
	while (directory.GetNextEntry(&entry, false) == B_OK) {
		char name[B_FILE_NAME_LENGTH];
		if (entry.IsFile() && entry.GetName(name) == B_OK && IsAudioName(name))
			return true;
	}
	return false;
}


void
FindAudioFolders(const char* folder, BStringList& folders)
{
	if (HoldsAudio(folder))
		folders.Add(folder);

	BDirectory directory(folder);
	BEntry entry;
	// links and other volumes mounted inside are left alone
	struct stat here;
	if (directory.GetStat(&here) != B_OK)
		return;
	while (directory.GetNextEntry(&entry, false) == B_OK) {
		struct stat st;
		if (entry.GetStat(&st) != B_OK || !S_ISDIR(st.st_mode) || st.st_dev != here.st_dev)
			continue;
		BPath path(&entry);
		FindAudioFolders(path.Path(), folders);
	}
}


// Tracker's saved columns include each one's attribute name as plain text.
bool
HasMusicColumns(const BMessage& layout)
{
	const char* name;
	for (int32 i = 0; layout.FindString("name", i, &name) == B_OK; i++) {
		const void* data;
		ssize_t size;
		if (strcmp(name, "_trk/columns_le") != 0
			|| layout.FindData("data", B_RAW_TYPE, i, &data, &size) != B_OK)
			continue;
		const char* start = static_cast<const char*>(data);
		const char* end = start + size;
		for (const char* prefix : { "Audio:", "Media:" }) {
			if (std::search(start, end, prefix, prefix + strlen(prefix)) != end)
				return true;
		}
	}
	return false;
}


status_t
ApplyLayout(const char* folder, const BMessage& layout)
{
	if (!HoldsAudio(folder))
		return B_NOT_ALLOWED;
	BNode node(folder);
	if (node.InitCheck() != B_OK)
		return node.InitCheck();

	const char* name;
	for (int32 i = 0; layout.FindString("name", i, &name) == B_OK; i++) {
		const void* data;
		ssize_t size;
		if (layout.FindData("data", B_RAW_TYPE, i, &data, &size) != B_OK)
			return B_BAD_DATA;
		ssize_t written = node.WriteAttr(name, layout.GetInt32("type", i, B_RAW_TYPE), 0,
			data, size);
		if (written != size)
			return written < 0 ? (status_t)written : B_IO_ERROR;
	}
	return B_OK;
}
