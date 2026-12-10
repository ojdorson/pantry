#include "Playlist.h"

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <Path.h>

#include <string.h>
#include <sys/stat.h>

#include "History.h"
#include "Writer.h"


static bool
IsPlaylist(const char* name)
{
	const char* dot = strrchr(name, '.');
	return dot != NULL && (strcasecmp(dot, ".m3u") == 0 || strcasecmp(dot, ".m3u8") == 0);
}


static void
Find(const BEntry& entry, std::vector<BString>& playlists)
{
	struct stat st;
	char name[B_FILE_NAME_LENGTH];
	if (entry.GetStat(&st) != B_OK || entry.GetName(name) != B_OK || name[0] == '.')
		return;
	if (S_ISDIR(st.st_mode)) {
		BDirectory directory(&entry);
		BEntry child;
		while (directory.GetNextEntry(&child, false) == B_OK)
			Find(child, playlists);
	} else if (S_ISREG(st.st_mode) && IsPlaylist(name))
		playlists.push_back(BPath(&entry).Path());
}


void
FindPlaylists(const std::vector<BString>& folders, std::vector<BString>& playlists)
{
	for (const BString& folder : folders) {
		BEntry root(folder.String(), true);
		if (root.InitCheck() == B_OK)
			Find(root, playlists);
	}
}


static bool
ReadAll(const BString& path, BString& text)
{
	BFile file(path.String(), B_READ_ONLY);
	off_t size;
	if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK || size > (16 << 20))
		return false;
	char* buffer = text.LockBuffer(size + 1);
	ssize_t read = file.Read(buffer, size);
	if (read < 0)
		read = 0;
	buffer[read] = '\0';
	text.UnlockBuffer(read);
	return true;
}


// Joins and tidies a path without touching the disk: the old place no longer exists.
static BString
Resolve(const BString& folder, const BString& entry)
{
	BString full = entry.StartsWith("/") ? entry : BString(folder) << "/" << entry;
	std::vector<BString> parts;
	int32 start = 0;
	while (start <= full.Length()) {
		int32 end = full.FindFirst('/', start);
		if (end < 0)
			end = full.Length();
		BString part;
		full.CopyInto(part, start, end - start);
		if (part == "..") {
			if (!parts.empty())
				parts.pop_back();
		} else if (!part.IsEmpty() && part != ".")
			parts.push_back(part);
		start = end + 1;
	}
	BString result;
	for (const BString& part : parts)
		result << "/" << part;
	return result;
}


static BString
RelativeTo(const BString& folder, const BString& target)
{
	std::vector<BString> from, to;
	for (auto* pair : { &from, &to }) {
		const BString& source = pair == &from ? folder : target;
		int32 start = 1;
		while (start <= source.Length()) {
			int32 end = source.FindFirst('/', start);
			if (end < 0)
				end = source.Length();
			BString part;
			source.CopyInto(part, start, end - start);
			if (!part.IsEmpty())
				pair->push_back(part);
			start = end + 1;
		}
	}
	size_t common = 0;
	while (common < from.size() && common + 1 < to.size() && from[common] == to[common])
		common++;
	BString result;
	for (size_t i = common; i < from.size(); i++)
		result << "../";
	for (size_t i = common; i < to.size(); i++) {
		if (i > common)
			result << "/";
		result << to[i];
	}
	return result;
}


// Calls change with each entry line (without its line end); if it returns true the line is
// replaced.
static BString
Rewrite(const BString& text, const BString& folder, const MoveMap& moves, int32& changed)
{
	BString out;
	int32 start = 0;
	while (start < text.Length()) {
		int32 end = text.FindFirst('\n', start);
		bool last = end < 0;
		if (last)
			end = text.Length();
		BString line;
		text.CopyInto(line, start, end - start);
		BString ending;
		if (line.EndsWith("\r")) {
			line.Truncate(line.Length() - 1);
			ending = "\r";
		}
		if (!line.IsEmpty() && !line.StartsWith("#")) {
			auto found = moves.find(Resolve(folder, line));
			if (found != moves.end()) {
				line = line.StartsWith("/") ? found->second : RelativeTo(folder, found->second);
				changed++;
			}
		}
		out << line << ending;
		if (!last)
			out << "\n";
		start = end + 1;
	}
	return out;
}


void
AffectedPlaylists(const std::vector<BString>& playlists, const MoveMap& moves,
	std::vector<BString>& affected)
{
	for (const BString& playlist : playlists) {
		BString text;
		if (!ReadAll(playlist, text))
			continue;
		BPath folder(playlist.String());
		folder.GetParent(&folder);
		int32 changed = 0;
		Rewrite(text, folder.Path(), moves, changed);
		if (changed > 0)
			affected.push_back(playlist);
	}
}


status_t
UpdatePlaylist(const BString& path, const MoveMap& moves, int32& entries, BString& error)
{
	BString text;
	if (!ReadAll(path, text)) {
		error = "the playlist can't be read";
		return B_IO_ERROR;
	}
	BPath folder(path.String());
	folder.GetParent(&folder);
	entries = 0;
	BString updated = Rewrite(text, folder.Path(), moves, entries);
	if (entries == 0)
		return B_OK;

	status_t status = ReplaceTextFile(path, updated, error);
	if (status != B_OK)
		return status;
	HistoryEntry entry;
	entry.kind = "playlist";
	entry.path = path;
	entry.oldText = text;
	entry.summary.SetToFormat("playlist updated, %d entries", (int)entries);
	return AddHistory(entry);
}
