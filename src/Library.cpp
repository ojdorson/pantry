#include "Library.h"

#include "Fields.h"

#include <Directory.h>
#include <Entry.h>
#include <Node.h>
#include <OS.h>
#include <Path.h>

#include <ctype.h>
#include <string.h>
#include <sys/stat.h>

#include <algorithm>
#include <map>
#include <mutex>
#include <thread>


void
FindDifferences(const Track& track, std::vector<Difference>& differences)
{
	const TagInfo& tags = track.tags;
	const AttributeState& attributes = track.attributes;
	for (int i = 0; i < F_COUNT; i++) {
		Field field = (Field)i;
		const BString& tag = tags.values[i];
		const BString& attribute = attributes.values[i];
		bool same = SameValue(field, tag, attribute);
		if (tag.IsEmpty() && attribute.IsEmpty())
			continue;
		if (same && !attributes.twinDiffers[i])
			continue;

		Difference difference;
		difference.field = field;
		difference.tag = tag;
		difference.attribute = attribute;
		if (same) {
			difference.origin = ORIGIN_TAGS;
			difference.twin = true;
		} else if (attribute.IsEmpty())
			difference.origin = ORIGIN_TAGS;
		else if (tag.IsEmpty())
			difference.origin = ORIGIN_ATTRIBUTES;
		else if (attributes.synced.IsEmpty())
			difference.origin = ORIGIN_UNKNOWN;
		else if (SnapshotHolds(attributes.synced, field, attribute))
			difference.origin = ORIGIN_TAGS;
		else if (SnapshotHolds(attributes.synced, field, tag))
			difference.origin = ORIGIN_ATTRIBUTES;
		else
			difference.origin = ORIGIN_UNKNOWN;
		differences.push_back(difference);
	}
}


int32
DiscOf(const Track& track)
{
	int32 disc = atoi(track.tags.values[F_DISC].String());
	if (disc > 0)
		return disc;
	return track.folderDisc > 0 ? track.folderDisc : 1;
}


void
SortTracks(std::vector<Track>& tracks)
{
	std::stable_sort(tracks.begin(), tracks.end(), [](const Track& a, const Track& b) {
		int discA = DiscOf(a);
		int discB = DiscOf(b);
		if (discA != discB)
			return discA < discB;
		int numberA = atoi(a.tags.values[F_TRACK].String());
		int numberB = atoi(b.tags.values[F_TRACK].String());
		if (numberA != numberB)
			return numberA < numberB;
		return a.name.ICompare(b.name) < 0;
	});
}


static BString
MostCommon(const std::vector<Track>& tracks, Field field)
{
	std::map<BString, int> counts;
	for (const Track& track : tracks) {
		const BString& value = track.tags.values[field];
		if (!value.IsEmpty())
			counts[value]++;
	}
	BString best;
	int bestCount = 0;
	for (const auto& entry : counts) {
		if (entry.second > bestCount) {
			best = entry.first;
			bestCount = entry.second;
		}
	}
	return best;
}


static BString
SortKey(const BString& text)
{
	BString key = PlainPunctuation(text);
	key.ToLower();
	return key;
}


bool
Album::IsCopyOf(const Album& other) const
{
	if (folder == other.folder || tracks.size() != other.tracks.size() || tracks.empty()
		|| name.IsEmpty() || SortKey(name) != SortKey(other.name)
		|| SortKey(artist) != SortKey(other.artist))
		return false;
	const BString& mine = tracks[0].tags.values[F_MB_RELEASE];
	const BString& theirs = other.tracks[0].tags.values[F_MB_RELEASE];
	return mine.IsEmpty() || theirs.IsEmpty() || mine == theirs;
}


int32
CounterpartIndex(const Album& first, const Album& copy, size_t index)
{
	const Track& track = copy.tracks[index];
	const BString& number = track.tags.values[F_TRACK];
	if (!number.IsEmpty()) {
		int32 found = -1;
		for (size_t i = 0; i < first.tracks.size(); i++) {
			if (first.tracks[i].tags.values[F_TRACK] == number
				&& DiscOf(first.tracks[i]) == DiscOf(track)) {
				if (found >= 0)
					return first.tracks.size() == copy.tracks.size() ? (int32)index : -1;
				found = i;
			}
		}
		if (found >= 0)
			return found;
	}
	return first.tracks.size() == copy.tracks.size() ? (int32)index : -1;
}


void
Album::Summarize()
{
	name = MostCommon(tracks, F_ALBUM);
	artist = MostCommon(tracks, F_ALBUMARTIST);
	if (artist.IsEmpty())
		artist = MostCommon(tracks, F_ARTIST);
	if (name.IsEmpty())
		name = BPath(folder.String()).Leaf();

	unreadable = missingAttributes = differing = tagsChanged = attributesEdited = needsReview = 0;
	for (const Track& track : tracks) {
		if (!track.readable) {
			unreadable++;
			continue;
		}
		if (track.attributes.status == "Needs review")
			needsReview++;
		bool any = false;
		for (int i = 0; i < kShownFields; i++)
			any = any || !track.attributes.values[i].IsEmpty();
		if (!any)
			missingAttributes++;

		std::vector<Difference> differences;
		FindDifferences(track, differences);
		if (differences.empty())
			continue;
		differing++;
		bool fromTags = false, fromAttributes = false;
		for (const Difference& difference : differences) {
			fromTags = fromTags || difference.origin == ORIGIN_TAGS;
			fromAttributes = fromAttributes || difference.origin == ORIGIN_ATTRIBUTES;
		}
		if (fromTags)
			tagsChanged++;
		if (fromAttributes)
			attributesEdited++;
	}
}


namespace {

struct Listed {
	BString		path;
	BString		name;
	BString		albumKey;
	time_t		created;
	int32		disc;
};


int32
DiscNumber(const char* name)
{
	BString folder(name);
	folder.ToLower();
	for (const char* word : { "cd", "disc", "disk" }) {
		if (folder.StartsWith(word)) {
			const char* rest = folder.String() + strlen(word);
			while (*rest == ' ' || *rest == '_' || *rest == '-')
				rest++;
			return isdigit((unsigned char)*rest) ? atoi(rest) : 0;
		}
	}
	return 0;
}


void
List(const BEntry& entry, const std::atomic<bool>& cancel, const BString& parentFolder,
	std::map<BString, std::vector<Listed>>& albums, std::map<BString, bool>& discFolders)
{
	struct stat st;
	char name[B_FILE_NAME_LENGTH];
	if (cancel || entry.GetStat(&st) != B_OK || entry.GetName(name) != B_OK || name[0] == '.')
		return;
	BPath path(&entry);

	if (S_ISDIR(st.st_mode)) {
		BDirectory directory(&entry);
		BEntry child;
		while (!cancel && directory.GetNextEntry(&child, false) == B_OK)
			List(child, cancel, BString(path.Path()), albums, discFolders);
		return;
	}
	if (!S_ISREG(st.st_mode) || !IsAudioFile(name))
		return;

	BString key = parentFolder;
	BPath parent(parentFolder.String());
	// a disc folder joins its siblings as one album
	int32 disc = DiscNumber(parent.Leaf());
	if (disc > 0 && parent.GetParent(&parent) == B_OK) {
		key = parent.Path();
		discFolders[key] = true;
	}
	Listed item;
	item.disc = disc;
	item.path = path.Path();
	item.name = name;
	item.albumKey = key;
	item.created = st.st_crtime;
	albums[key].push_back(item);
}


void
ReadTrack(const Listed& item, Track& track)
{
	track.path = item.path;
	track.name = item.name;
	track.created = item.created;
	track.folderDisc = item.disc;
	track.readable = ReadTags(item.path.String(), track.tags) == B_OK;
	BNode node(item.path.String());
	ReadAttributes(node, track.attributes);
}

}	// namespace


ScanReport
ScanFolder(const BString& folder, const std::atomic<bool>& cancel, int threads,
	const std::function<void(AlbumPointer)>& found)
{
	ScanReport report;
	bigtime_t start = system_time();
	std::map<BString, std::vector<Listed>> listed;
	std::map<BString, bool> discFolders;
	BEntry root(folder.String(), true);
	if (root.InitCheck() == B_OK)
		List(root, cancel, folder, listed, discFolders);
	report.listTime = system_time() - start;

	start = system_time();
	std::vector<std::pair<BString, std::vector<Listed>*>> work;
	for (auto& entry : listed)
		work.push_back({ entry.first, &entry.second });

	// each worker reads whole albums, so a folder of many small ones keeps every thread busy
	std::atomic<size_t> next(0);
	std::atomic<int32> files(0);
	std::mutex lock;
	auto read = [&]() {
		for (size_t i = next++; i < work.size() && !cancel; i = next++) {
			const std::vector<Listed>& items = *work[i].second;
			AlbumPointer album(new Album);
			album->folder = work[i].first;
			album->discFolders = discFolders.count(work[i].first) > 0;
			album->tracks.resize(items.size());
			for (size_t j = 0; j < items.size(); j++)
				ReadTrack(items[j], album->tracks[j]);
			SortTracks(album->tracks);
			album->Summarize();
			files += items.size();
			std::lock_guard<std::mutex> guard(lock);
			report.albums++;
			found(album);
		}
	};
	std::vector<std::thread> pool;
	for (int i = 1; i < std::min<int>(threads, work.size()); i++)
		pool.emplace_back(read);
	read();
	for (std::thread& thread : pool)
		thread.join();
	report.files = files;
	report.readTime = system_time() - start;
	return report;
}
