#include "GenreView.h"

#include <Button.h>
#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <LayoutBuilder.h>
#include <Menu.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StatusBar.h>
#include <StringView.h>

#include <algorithm>
#include <thread>

#include "App.h"
#include "Messages.h"
#include "Suite.h"
#include "Writer.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "GenreView"


static const uint32 kFixSpellings = 'gnFx';
static const uint32 kChooseGenre = 'gnCh';
static const uint32 kGenreChosen = 'gnCd';
static const uint32 kGenreProgress = 'gnPr';
static const uint32 kGenreDone = 'gnDn';
static const uint32 kGenreSelected = 'gnSl';


GenreView::GenreView(const BMessenger& identify)
	:
	BView("genres", B_WILL_DRAW),
	fIdentify(identify)
{
	const float em = be_plain_font->Size();
	fListView = new BColumnListView("genres", B_NAVIGABLE, B_FANCY_BORDER);
	fListView->AddColumn(new BStringColumn(B_TRANSLATE("In the files"), em * 18, em * 8, em * 50,
		B_TRUNCATE_END), 0);
	fListView->AddColumn(new BStringColumn(B_TRANSLATE("Becomes"), em * 18, em * 8, em * 50,
		B_TRUNCATE_END), 1);
	fListView->AddColumn(new BStringColumn(B_TRANSLATE("Tracks"), em * 5, em * 4, em * 10,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 2);
	fListView->AddColumn(new BStringColumn(B_TRANSLATE("Albums"), em * 5, em * 4, em * 10,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 3);
	fListView->AddColumn(new BStringColumn(B_TRANSLATE("State"), em * 12, em * 6, em * 30,
		B_TRUNCATE_END), 4);
	fListView->SetSortingEnabled(false);
	fListView->SetSelectionMessage(new BMessage(kGenreSelected));

	fFix = new BButton("fix", B_TRANSLATE("Fix the spellings"), new BMessage(kFixSpellings));
	fChoose = new BButton("choose", B_TRANSLATE("Choose a genre" B_UTF8_ELLIPSIS),
		new BMessage(kChooseGenre));
	fChoose->SetEnabled(false);
	fStatus = new BStringView("status", "");
	fStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fProgress = new BStatusBar("progress");
	fProgress->Hide();

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BStringView("intro", B_TRANSLATE(
			"Every spelling of genre in the library, set against the shared genre list.")))
		.Add(fListView)
		.AddGroup(B_HORIZONTAL)
			.Add(fFix)
			.Add(fChoose)
			.Add(fStatus)
		.End()
		.Add(fProgress)
	.End();
}


void
GenreView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fFix->SetTarget(this);
	fChoose->SetTarget(this);
	fListView->SetTarget(this);
}


void
GenreView::Show(const std::vector<AlbumPointer>& albums)
{
	if (fBusy)
		return;
	std::vector<std::string> mine = UserGenres();
	fList = GenreList::Make(mine);

	std::map<BString, size_t> index;
	fGroups.clear();
	for (const AlbumPointer& album : albums) {
		std::vector<const Album*> members(1, album.get());
		for (const AlbumPointer& copy : album->copies)
			members.push_back(copy.get());
		for (const Album* member : members) {
			for (const Track& track : member->tracks) {
				if (!track.readable)
					continue;
				BString raw = track.tags.values[F_GENRE];
				auto found = index.find(raw);
				if (found == index.end()) {
					Group group;
					group.raw = raw;
					GenreResult result = fList.Clean(raw.String());
					group.proposed = result.value.c_str();
					for (const std::string& piece : result.unknown)
						group.unknown.push_back(piece.c_str());
					index[raw] = fGroups.size();
					fGroups.push_back(group);
					found = index.find(raw);
				}
				Group& group = fGroups[found->second];
				group.paths.push_back(track.path);
				group.folders.insert(member->folder);
			}
		}
	}
	_Fill();
}


void
GenreView::_Fill()
{
	fListView->Clear();
	fRows.clear();

	std::vector<size_t> order;
	for (size_t i = 0; i < fGroups.size(); i++)
		order.push_back(i);
	auto rank = [&](const Group& g) {
		if (g.raw.IsEmpty())
			return 1;
		if (!g.unknown.empty())
			return 0;
		return g.proposed == g.raw ? 3 : 2;
	};
	std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
		int x = rank(fGroups[a]), y = rank(fGroups[b]);
		if (x != y)
			return x < y;
		return fGroups[a].paths.size() > fGroups[b].paths.size();
	});

	int32 spellings = 0, needLook = 0, tracks = 0;
	for (size_t i : order) {
		const Group& group = fGroups[i];
		BString state, becomes = group.proposed;
		if (group.raw.IsEmpty()) {
			state = B_TRANSLATE("No genre");
			needLook += group.paths.size();
			becomes = "";
		} else if (!group.unknown.empty()) {
			state = B_TRANSLATE("Needs a look");
			needLook += group.paths.size();
		} else if (group.proposed != group.raw) {
			state = B_TRANSLATE("Spelling");
			spellings += group.paths.size();
		} else
			state = B_TRANSLATE("In the list");
		tracks += group.paths.size();

		BString trackCount, albumCount;
		trackCount << (int32)group.paths.size();
		albumCount << (int32)group.folders.size();
		BRow* row = new BRow();
		row->SetField(new BStringField(group.raw.IsEmpty() ? "" : group.raw.String()), 0);
		row->SetField(new BStringField(becomes), 1);
		row->SetField(new BStringField(trackCount), 2);
		row->SetField(new BStringField(albumCount), 3);
		row->SetField(new BStringField(state), 4);
		fListView->AddRow(row);
		fRows[row] = i;
	}
	fFix->SetEnabled(spellings > 0);
	BString text;
	text.SetToFormat(B_TRANSLATE("%d tracks. %d need a different spelling, %d need a look."),
		(int)tracks, (int)spellings, (int)needLook);
	fStatus->SetText(text);
}


void
GenreView::_Write(const std::vector<std::pair<BString, BString>>& changes,
	const std::set<BString>& folders)
{
	if (changes.empty())
		return;
	fBusy = true;
	fFix->SetEnabled(false);
	fChoose->SetEnabled(false);
	fProgress->SetMaxValue(changes.size());
	fProgress->Reset();
	fProgress->Show();
	fStatus->SetText(B_TRANSLATE("Writing genres" B_UTF8_ELLIPSIS));

	WriteOptions options;
	options.twins = gSettings.twins;
	options.id3Version = gSettings.id3Version;
	BMessenger self(this);
	std::vector<BString> folderList(folders.begin(), folders.end());
	std::thread([self, changes, folderList, options]() {
		int32 done = 0, failed = 0;
		BString firstError;
		for (const auto& change : changes) {
			WriteJob job;
			job.path = change.first;
			job.tags[F_GENRE] = change.second;
			job.attributes[F_GENRE] = change.second;
			job.summary = "genre";
			BString error;
			if (ApplyJob(job, options, error) != B_OK) {
				failed++;
				if (firstError.IsEmpty())
					firstError = error;
			}
			BMessage progress(kGenreProgress);
			progress.AddInt32("done", ++done);
			self.SendMessage(&progress);
		}
		BMessage finished(kGenreDone);
		finished.AddInt32("failed", failed);
		finished.AddString("error", firstError);
		for (const BString& folder : folderList)
			finished.AddString("folder", folder);
		self.SendMessage(&finished);
	}).detach();
}


void
GenreView::_ChooseFor(const Group& group)
{
	BPopUpMenu* menu = new BPopUpMenu("genres", false, false);
	for (const std::string& top : fList.TopLevel()) {
		std::vector<std::string> children = fList.Children(top);
		BMessage* chosen = new BMessage(kGenreChosen);
		chosen->AddString("genre", top.c_str());
		if (children.empty()) {
			menu->AddItem(new BMenuItem(top.c_str(), chosen));
			continue;
		}
		BMenu* sub = new BMenu(top.c_str());
		sub->AddItem(new BMenuItem(top.c_str(), chosen));
		sub->AddSeparatorItem();
		for (const std::string& child : children) {
			BMessage* childChosen = new BMessage(kGenreChosen);
			childChosen->AddString("genre", child.c_str());
			sub->AddItem(new BMenuItem(child.c_str(), childChosen));
		}
		menu->AddItem(sub);
	}
	menu->SetTargetForItems(this);
	for (int32 i = 0; i < menu->CountItems(); i++) {
		BMenuItem* item = menu->ItemAt(i);
		if (item->Submenu() != NULL)
			item->Submenu()->SetTargetForItems(this);
	}
	BRect frame = fChoose->ConvertToScreen(fChoose->Bounds());
	menu->Go(BPoint(frame.left, frame.bottom), true, true, frame, true);
}


void
GenreView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kGenreSelected:
			fChoose->SetEnabled(!fBusy && fListView->CurrentSelection() != NULL);
			break;

		case kFixSpellings:
		{
			std::vector<std::pair<BString, BString>> changes;
			std::set<BString> folders;
			for (const Group& group : fGroups) {
				if (group.raw.IsEmpty() || !group.unknown.empty() || group.proposed == group.raw)
					continue;
				for (const BString& path : group.paths)
					changes.push_back({ path, group.proposed });
				folders.insert(group.folders.begin(), group.folders.end());
			}
			_Write(changes, folders);
			break;
		}

		case kChooseGenre:
		{
			auto found = fRows.find(fListView->CurrentSelection());
			if (found != fRows.end())
				_ChooseFor(fGroups[found->second]);
			break;
		}

		case kGenreChosen:
		{
			auto found = fRows.find(fListView->CurrentSelection());
			BString genre = message->GetString("genre", "");
			if (found == fRows.end() || genre.IsEmpty())
				break;
			const Group& group = fGroups[found->second];
			genre = fList.Clean(genre.String()).value.c_str();
			std::vector<std::pair<BString, BString>> changes;
			for (const BString& path : group.paths)
				changes.push_back({ path, genre });
			_Write(changes, group.folders);
			break;
		}

		case kGenreProgress:
			fProgress->SetTo(message->GetInt32("done", 0));
			break;

		case kGenreDone:
		{
			fBusy = false;
			fProgress->Hide();
			int32 failed = message->GetInt32("failed", 0);
			BMessage rescan(kMsgWorkDone);
			rescan.AddBool("keep", true);
			rescan.AddInt32("failed", failed);
			rescan.AddString("error", message->GetString("error", ""));
			BString folder;
			for (int32 i = 0; message->FindString("folder", i, &folder) == B_OK; i++)
				rescan.AddString(i == 0 ? "folder" : "copy", folder);
			fIdentify.SendMessage(&rescan);
			fStatus->SetText(B_TRANSLATE("Done. Changes can be undone in History."));
			Window()->PostMessage(kMsgTabChanged);
			break;
		}

		default:
			BView::MessageReceived(message);
	}
}
