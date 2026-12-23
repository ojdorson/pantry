#include "TodoView.h"

#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <LayoutBuilder.h>
#include <StringView.h>

#include "Genres.h"
#include "Messages.h"
#include "Suite.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TodoView"


TodoView::TodoView()
	:
	BView("todo", B_WILL_DRAW)
{
	const float em = be_plain_font->Size();
	fList = new BColumnListView("todo", B_NAVIGABLE, B_FANCY_BORDER);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("To do"), em * 22, em * 8, em * 50,
		B_TRUNCATE_END), 0);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Album"), em * 20, em * 8, em * 60,
		B_TRUNCATE_END), 1);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Artist"), em * 14, em * 6, em * 50,
		B_TRUNCATE_END), 2);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Tracks"), em * 5, em * 4, em * 10,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 3);
	fList->SetSortingEnabled(false);
	fList->SetInvocationMessage(new BMessage(kMsgTodoInvoked));

	fSummary = new BStringView("summary", "");
	fSummary->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BStringView("intro", B_TRANSLATE(
			"Albums that still need something. Double-click one to open it.")))
		.Add(fList)
		.Add(fSummary)
	.End();
}


void
TodoView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fList->SetTarget(this);
}


void
TodoView::Show(const std::vector<AlbumPointer>& albums)
{
	fList->Clear();
	fRows.clear();

	struct Kind {
		const char*	label;
		int32		(*count)(const Album&);
	};
	static const Kind kKinds[] = {
		{ B_TRANSLATE_MARK("Match needs review"), [](const Album& album) {
			return album.needsReview; } },
		{ B_TRANSLATE_MARK("No MusicBrainz release"), [](const Album& album) {
			int32 count = 0;
			for (const Track& track : album.tracks)
				count += track.readable && track.tags.values[F_MB_RELEASE].IsEmpty();
			return count; } },
		{ B_TRANSLATE_MARK("No genre"), [](const Album& album) {
			int32 count = 0;
			for (const Track& track : album.tracks)
				count += track.readable && track.tags.values[F_GENRE].IsEmpty();
			return count; } },
		{ B_TRANSLATE_MARK("Genre not in the list"), [](const Album& album) {
			static GenreList list = GenreList::Make(UserGenres());
			int32 count = 0;
			for (const Track& track : album.tracks) {
				if (track.readable && !track.tags.values[F_GENRE].IsEmpty()
						&& !list.Clean(track.tags.values[F_GENRE].String()).unknown.empty())
					count++;
			}
			return count; } },
		{ B_TRANSLATE_MARK("No cover art"), [](const Album& album) {
			int32 count = 0;
			for (const Track& track : album.tracks)
				count += track.readable && !track.tags.hasCover;
			return count; } },
		{ B_TRANSLATE_MARK("No ReplayGain"), [](const Album& album) {
			int32 count = 0;
			for (const Track& track : album.tracks)
				count += track.readable && !track.tags.hasReplayGain;
			return count; } },
		{ B_TRANSLATE_MARK("Tags and attributes differ"), [](const Album& album) {
			return album.differing; } },
		{ B_TRANSLATE_MARK("Can't be read"), [](const Album& album) {
			return album.unreadable; } },
	};

	int32 total = 0;
	for (const Kind& kind : kKinds) {
		for (const AlbumPointer& album : albums) {
			int32 count = kind.count(*album);
			if (count <= 0)
				continue;
			BString tracks;
			tracks << count;
			BRow* row = new BRow();
			row->SetField(new BStringField(B_TRANSLATE_NOCOLLECT(kind.label)), 0);
			row->SetField(new BStringField(album->name), 1);
			row->SetField(new BStringField(album->artist), 2);
			row->SetField(new BStringField(tracks), 3);
			fList->AddRow(row);
			fRows[row] = album->folder;
			total++;
		}
	}
	BString text;
	if (total == 0)
		text = B_TRANSLATE("Nothing to do.");
	else
		text.SetToFormat(B_TRANSLATE("%d items."), (int)total);
	fSummary->SetText(text);
}


void
TodoView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgTodoInvoked:
		{
			auto found = fRows.find(fList->CurrentSelection());
			if (found == fRows.end())
				break;
			BMessage show(kMsgShowAlbum);
			show.AddString("folder", found->second);
			Window()->PostMessage(&show);
			break;
		}

		default:
			BView::MessageReceived(message);
	}
}
