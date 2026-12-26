#include "TodoView.h"

#include <algorithm>

#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <Button.h>
#include <GroupLayout.h>
#include <GroupView.h>
#include <LayoutBuilder.h>
#include <SpaceLayoutItem.h>
#include <StringFormat.h>
#include <StringView.h>

#include "Genres.h"
#include "Messages.h"
#include "Suite.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TodoView"


struct Kind {
	const char*	label;
	int32		tab;		// the tool that fixes it, in the Albums tab
	const char*	action;		// the button that opens it with those albums chosen
	bool		start;		// and starts the work
	int32		(*count)(const Album&);
};

static const Kind kKinds[] = {
	{ B_TRANSLATE_MARK("Match needs review"), 0, B_TRANSLATE_MARK("{0, plural, one{Review # album} other{Review # albums}}"),
		false, [](const Album& album) {
		return album.needsReview; } },
	{ B_TRANSLATE_MARK("No genre"), 0, B_TRANSLATE_MARK("{0, plural, one{Show # album} other{Show # albums}}"),
		false, [](const Album& album) {
		int32 count = 0;
		for (const Track& track : album.tracks)
			count += track.readable && track.tags.values[F_GENRE].IsEmpty();
		return count; } },
	{ B_TRANSLATE_MARK("Genre not in the list"), 0, B_TRANSLATE_MARK("{0, plural, one{Show # album} other{Show # albums}}"),
		false, [](const Album& album) {
		static GenreList list = GenreList::Make(UserGenres());
		int32 count = 0;
		for (const Track& track : album.tracks) {
			if (track.readable && !track.tags.values[F_GENRE].IsEmpty()
					&& !list.Clean(track.tags.values[F_GENRE].String()).unknown.empty())
				count++;
		}
		return count; } },
	{ B_TRANSLATE_MARK("No cover art"), 1, B_TRANSLATE_MARK("{0, plural, one{Find covers for # album} other{Find covers for # albums}}"),
		false, [](const Album& album) {
		int32 count = 0;
		for (const Track& track : album.tracks)
			count += track.readable && !track.tags.hasCover;
		return count; } },
	{ B_TRANSLATE_MARK("No ReplayGain"), 2, B_TRANSLATE_MARK("{0, plural, one{Measure # album} other{Measure # albums}}"),
		true, [](const Album& album) {
		int32 count = 0;
		for (const Track& track : album.tracks)
			count += track.readable && !track.tags.hasReplayGain;
		return count; } },
	{ B_TRANSLATE_MARK("Tags and attributes differ"), 0, B_TRANSLATE_MARK("{0, plural, one{Review # album} other{Review # albums}}"),
		false, [](const Album& album) {
		return album.differing; } },
	{ B_TRANSLATE_MARK("Can't be read"), 0, B_TRANSLATE_MARK("{0, plural, one{Show # album} other{Show # albums}}"),
		false, [](const Album& album) {
		return album.unreadable; } },
};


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
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Format"), em * 6, em * 4, em * 12,
		B_TRUNCATE_END), 3);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Tracks"), em * 5, em * 4, em * 10,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 4);
	fList->SetSortingEnabled(false);
	fList->SetInvocationMessage(new BMessage(kMsgTodoInvoked));

	fActions = new BView("actions", 0);
	fActions->SetLayout(new BGroupLayout(B_HORIZONTAL, B_USE_DEFAULT_SPACING));

	fSummary = new BStringView("summary", "");
	fSummary->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BStringView("intro", B_TRANSLATE(
			"Albums that still need something. Double-click one to open it.")))
		.Add(fActions)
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
	fKindFolders.clear();
	while (BView* old = fActions->ChildAt(0)) {
		old->RemoveSelf();
		delete old;
	}
	while (fActions->GetLayout()->CountItems() > 0)
		delete fActions->GetLayout()->RemoveItem((int32)0);

	// one line per album: the formats that need it are listed, whichever folder holds them
	int32 total = 0;
	for (int32 k = 0; k < (int32)(sizeof(kKinds) / sizeof(kKinds[0])); k++) {
		const Kind& kind = kKinds[k];
		for (const AlbumPointer& album : albums) {
			std::vector<const Album*> members = { album.get() };
			for (const AlbumPointer& copy : album->copies)
				members.push_back(copy.get());
			int32 most = 0;
			BString formats;
			for (const Album* member : members) {
				int32 count = kind.count(*member);
				if (count <= 0)
					continue;
				most = std::max(most, count);
				BString format;
				if (!member->tracks.empty()) {
					int32 dot = member->tracks[0].path.FindLast('.');
					if (dot >= 0)
						member->tracks[0].path.CopyInto(format, dot + 1, 8);
					format.ToUpper();
				}
				if (formats.FindFirst(format) < 0)
					formats << (formats.IsEmpty() ? "" : "; ") << format;
			}
			if (most <= 0)
				continue;
			BString tracks;
			tracks << most;
			BRow* row = new BRow();
			row->SetField(new BStringField(B_TRANSLATE_NOCOLLECT(kind.label)), 0);
			row->SetField(new BStringField(album->name), 1);
			row->SetField(new BStringField(album->artist), 2);
			row->SetField(new BStringField(formats), 3);
			row->SetField(new BStringField(tracks), 4);
			fList->AddRow(row);
			fRows[row] = { album->folder, kind.tab };
			fKindFolders[k].push_back(album->folder);
			total++;
		}
	}
	std::vector<BButton*> buttons;
	for (const auto& entry : fKindFolders) {
		const Kind& kind = kKinds[entry.first];
		BString words(B_TRANSLATE_NOCOLLECT(kind.label));
		words << ": ";
		BString count;
		BStringFormat albumsFormat(B_TRANSLATE("{0, plural, one{# album} other{# albums}}"));
		albumsFormat.Format(count, (int32)entry.second.size());
		words << count;
		BString action;
		BStringFormat actionFormat(B_TRANSLATE_NOCOLLECT(kind.action));
		actionFormat.Format(action, (int32)entry.second.size());
		BMessage* act = new BMessage(kMsgTodoAct);
		act->AddInt32("kind", entry.first);
		BButton* button = new BButton("act", action.String(), act);
		button->SetTarget(this);
		button->SetToolTip(words.String());
		buttons.push_back(button);
	}
	float widest = 0;
	for (BButton* button : buttons)
		widest = std::max(widest, button->PreferredSize().width);
	for (BButton* button : buttons) {
		button->SetExplicitMinSize(BSize(widest, B_SIZE_UNSET));
		button->SetExplicitMaxSize(BSize(widest, B_SIZE_UNSET));
		fActions->AddChild(button);
	}
	fActions->GetLayout()->AddItem(BSpaceLayoutItem::CreateGlue());
	fActions->InvalidateLayout();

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
			show.AddString("folder", found->second.first);
			show.AddInt32("tab", found->second.second);
			Window()->PostMessage(&show);
			break;
		}

		case kMsgTodoAct:
		{
			auto found = fKindFolders.find(message->GetInt32("kind", -1));
			if (found == fKindFolders.end())
				break;
			const Kind& kind = kKinds[found->first];
			BMessage show(kMsgShowAlbums);
			for (const BString& folder : found->second)
				show.AddString("folder", folder);
			show.AddInt32("tab", kind.tab);
			show.AddBool("start", kind.start);
			Window()->PostMessage(&show);
			break;
		}

		default:
			BView::MessageReceived(message);
	}
}
