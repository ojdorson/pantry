#include "Organize.h"

#include <Entry.h>
#include <Path.h>

#include <set>

#include "MusicBrainz.h"


BString
SafeComponent(const BString& name)
{
	// the same rules CD Masher names its files by
	BString safe(PlainPunctuation(name));
	safe.ReplaceAll("/", "-");
	for (int32 i = 0; i < safe.Length(); i++) {
		if ((uint8)safe[i] < 32)
			safe.SetByteAt(i, ' ');
	}
	safe.Trim();
	if (safe.StartsWith("."))
		safe.SetByteAt(0, '_');
	if (safe.Length() > 120) {
		int32 end = 120;
		while (end > 0 && ((uint8)safe[end] & 0xc0) == 0x80)
			end--;
		safe.Truncate(end);
		safe.Trim();
	}
	if (safe.IsEmpty())
		safe = "Unknown";
	return safe;
}


BString
AlbumRoot(const Album& album, const BString& library)
{
	BPath grandparent(album.folder.String());
	if (grandparent.GetParent(&grandparent) == B_OK && grandparent.GetParent(&grandparent) == B_OK
		&& BString(grandparent.Path()).StartsWith(library))
		return grandparent.Path();
	return library;
}


void
PlanMoves(const Album& album, const BString& root, const BString& compilations,
	std::vector<Move>& moves)
{
	BString artist = album.artist;
	bool compilation = artist.ICompare("Various Artists") == 0;
	BString top = compilation ? compilations : SafeComponent(artist);

	int32 discs = 1;
	for (const Track& track : album.tracks)
		discs = std::max<int32>(discs, DiscOf(track));

	std::set<BString> targets;
	for (const Track& track : album.tracks) {
		if (!track.readable)
			continue;
		BPath from(track.path.String());
		BString extension;
		const char* dot = strrchr(from.Leaf(), '.');
		if (dot != NULL)
			extension = dot;

		// one folder per album; a second disc shows in the name, as 2-01
		BString name;
		int number = atoi(track.tags.values[F_TRACK].String());
		// track 0 is a hidden track before the first, named 00
		if (!track.tags.values[F_TRACK].IsEmpty()) {
			if (discs > 1)
				name.SetToFormat("%d-%02d - ", (int)DiscOf(track), number);
			else
				name.SetToFormat("%02d - ", number);
		}
		BString title = track.tags.values[F_TITLE];
		if (compilation && !track.tags.values[F_ARTIST].IsEmpty())
			title.Prepend(BString(track.tags.values[F_ARTIST]).Append(" - "));
		name << SafeComponent(title.IsEmpty() ? BString(from.Leaf()) : title);
		if (title.IsEmpty() && dot != NULL)
			name.Truncate(name.Length() - strlen(dot));
		name << extension;

		BPath to(root.String());
		to.Append(top.String());
		to.Append(SafeComponent(album.name).String());
		to.Append(name.String());
		// a name that differs only in fancy punctuation is left as it is
		if (BString(to.Path()) == track.path || PlainPunctuation(track.path) == to.Path())
			continue;

		Move move;
		move.from = track.path;
		move.to = to.Path();
		move.conflict = BEntry(move.to.String()).Exists() || targets.count(move.to) > 0;
		targets.insert(move.to);
		moves.push_back(move);
	}
}
