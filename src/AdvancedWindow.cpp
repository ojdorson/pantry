#include "AdvancedWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <LayoutBuilder.h>
#include <Menu.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StatusBar.h>
#include <StringView.h>

#include <algorithm>
#include <thread>

#include "App.h"
#include "Discogs.h"
#include "Messages.h"
#include "Suite.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "AdvancedWindow"


static const uint32 kFound = 'adFd';
static const uint32 kSourcePicked = 'adPk';
static const uint32 kReplaceToggled = 'adRp';
static const uint32 kWriteIt = 'adWr';
static const uint32 kWriteProgress = 'adPr';
static const uint32 kWriteFinished = 'adFn';


static BString
Describe(const MBRelease& release)
{
	BString text(release.source);
	text << ": " << release.title;
	if (release.date.Length() >= 4)
		text << " (" << BString(release.date).Truncate(4) << ")";
	if (!release.country.IsEmpty())
		text << ", " << release.country;
	return text;
}


AdvancedWindow::AdvancedWindow(const AlbumPointer& album, const BMessenger& identify)
	:
	BWindow(BRect(100, 100, 900, 700), B_TRANSLATE("Advanced tagging"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fAlbum(album),
	fIdentify(identify),
	fGenres(GenreList::Make(UserGenres()))
{
	fStatus = new BStringView("status", B_TRANSLATE("Looking up" B_UTF8_ELLIPSIS));
	fSources = new BStringView("sources", "");
	fTracks = new BColumnListView("tracks", B_NAVIGABLE, B_FANCY_BORDER);
	fReplace = new BCheckBox("replace", B_TRANSLATE("Replace values the files already have"),
		new BMessage(kReplaceToggled));
	fWrite = new BButton("write", B_TRANSLATE("Write to the files"), new BMessage(kWriteIt));
	fWrite->SetEnabled(false);
	fProgress = new BStatusBar("progress");
	fProgress->Hide();

	BLayoutBuilder::Group<> layout(this, B_VERTICAL, B_USE_DEFAULT_SPACING);
	layout.SetInsets(B_USE_WINDOW_INSETS);
	layout.Add(fStatus);
	layout.Add(fSources);

	// the album's details, each with its source
	BView* albumBox = new BView("album", 0);
	BGridLayout* albumGrid = new BGridLayout(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING);
	albumBox->SetLayout(albumGrid);
	int row = 0;
	for (int i = 0; i < kCombinableCount; i++) {
		Field field = kCombinable[i];
		if (!IsAlbumField(field))
			continue;
		BMenuField* menu = _SourceMenu("album", field);
		fMenus.push_back(menu);
		BStringView* value = new BStringView("value", "");
		fAlbumValues.push_back(value);
		albumGrid->AddView(new BStringView("label", kFields[field].label), 0, row);
		albumGrid->AddView(menu, 1, row);
		albumGrid->AddView(value, 2, row);
		row++;
	}
	layout.Add(albumBox);

	// the tracks, with a source above each column
	const float em = be_plain_font->Size();
	fTracks->AddColumn(new BStringColumn("#", em * 3, em * 3, em * 3, B_TRUNCATE_END,
		B_ALIGN_RIGHT), 0);
	int column = 1;
	BView* menuRow = new BView("columns", 0);
	BGroupLayout* menuGroup = new BGroupLayout(B_HORIZONTAL, 0);
	menuRow->SetLayout(menuGroup);
	BView* spacer = new BView("spacer", 0);
	spacer->SetExplicitMinSize(BSize(em * 3 + 15, 1));
	spacer->SetExplicitMaxSize(BSize(em * 3 + 15, 1));
	menuGroup->AddView(spacer);
	for (int i = 0; i < kCombinableCount; i++) {
		Field field = kCombinable[i];
		if (IsAlbumField(field))
			continue;
		const float width = em * 17;
		fTracks->AddColumn(new BStringColumn(kFields[field].label, width, width, width,
			B_TRUNCATE_END), column++);
		BMenuField* menu = _SourceMenu("track", field);
		menu->SetExplicitMinSize(BSize(width, B_SIZE_UNSET));
		menu->SetExplicitMaxSize(BSize(width, B_SIZE_UNSET));
		fMenus.push_back(menu);
		menuGroup->AddView(menu);
	}
	menuGroup->AddItem(BSpaceLayoutItem::CreateGlue());
	fTracks->SetSortingEnabled(false);
	layout.Add(menuRow);
	layout.Add(fTracks);
	layout.AddGroup(B_HORIZONTAL)
		.Add(fReplace)
		.AddGlue()
		.Add(fWrite)
	.End();
	layout.Add(fProgress);

	ResizeTo(em * 100, em * 55);
	CenterOnScreen();
	_LookUp();
}


BMenuField*
AdvancedWindow::_SourceMenu(const char* name, Field field)
{
	BPopUpMenu* menu = new BPopUpMenu(B_TRANSLATE("(not looked up yet)"));
	BMenuField* menuField = new BMenuField(name, "", menu);
	menuField->SetEnabled(false);
	(void)field;
	return menuField;
}


void
AdvancedWindow::_LookUp()
{
	BMessenger self(this);
	AlbumPointer album = fAlbum;
	std::thread([self, album]() {
		std::vector<MBRelease> releases;
		std::vector<Proposal> proposals;
		FindReleases(*album, proposals);
		for (const Proposal& proposal : proposals) {
			if (releases.size() >= 3 || proposal.confidence < 55)
				break;
			releases.push_back(proposal.release);
		}
		std::vector<MBRelease> discogs;
		DiscogsSearch(album->name, album->artist, (int32)album->tracks.size(), discogs);
		BString note;
		if (DiscogsToken().empty())
			note = B_TRANSLATE("Discogs wasn't asked: no token is set.");
		// the best of the Discogs releases joins, by how well its tracks fit
		std::vector<std::pair<int32, MBRelease>> ranked;
		for (const MBRelease& release : discogs) {
			Proposal proposal;
			BuildProposal(*album, release, proposal);
			if (proposal.confidence >= 55)
				ranked.push_back({ proposal.confidence, release });
		}
		std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) {
			return a.first > b.first;
		});
		for (size_t i = 0; i < ranked.size() && i < 2; i++)
			releases.push_back(ranked[i].second);
		BMessage found(kFound);
		found.AddPointer("releases", new std::vector<MBRelease>(releases));
		found.AddString("note", note);
		self.SendMessage(&found);
	}).detach();
}


void
AdvancedWindow::_Setup()
{
	const std::vector<MBRelease>& sources = fCombination.sources;
	int m = 0;
	for (int i = 0; i < kCombinableCount; i++) {
		Field field = kCombinable[i];
		BMenuField* menuField = fMenus[m++];
		BMenu* menu = menuField->Menu();
		while (menu->CountItems() > 0)
			delete menu->RemoveItem((int32)0);
		BMessage* keep = new BMessage(kSourcePicked);
		keep->AddInt32("field", field);
		keep->AddInt32("source", SOURCE_FILE);
		BMenuItem* item = new BMenuItem(B_TRANSLATE("The files' own"), keep);
		menu->AddItem(item);
		menu->AddSeparatorItem();
		for (int32 s = 0; s < (int32)sources.size(); s++) {
			BMessage* pick = new BMessage(kSourcePicked);
			pick->AddInt32("field", field);
			pick->AddInt32("source", s);
			BString label(sources[s].source);
			label << " " << s + 1;
			if (IsAlbumField(field)) {
				BString value = SourceValue(fCombination, s, 0, field, fGenres);
				label << ": " << (value.IsEmpty() ? BString(B_TRANSLATE("(nothing)")) : value);
			} else {
				int32 count = 0;
				for (size_t t = 0; t < fAlbum->tracks.size(); t++)
					count += !SourceValue(fCombination, s, t, field, fGenres).IsEmpty();
				BString has;
				has.SetToFormat(B_TRANSLATE(": %d of %d tracks"), (int)count,
					(int)fAlbum->tracks.size());
				label << has;
			}
			BMenuItem* source = new BMenuItem(label, pick);
			menu->AddItem(source);
			if (fCombination.choice[field] == s)
				source->SetMarked(true);
		}
		if (fCombination.choice[field] == SOURCE_FILE)
			item->SetMarked(true);
		menu->SetTargetForItems(this);
		menuField->SetEnabled(true);
	}
}


void
AdvancedWindow::_Refresh()
{
	const Album& album = *fAlbum;
	// the album's details: what the first track would get
	int a = 0;
	for (int i = 0; i < kCombinableCount; i++) {
		Field field = kCombinable[i];
		if (!IsAlbumField(field))
			continue;
		int32 from;
		BString value = CombinedValue(fCombination, 0, field, fGenres, &from);
		BString text(value);
		if (from == SOURCE_FILE && !value.IsEmpty())
			text << "  " << B_TRANSLATE("(from the files)");
		else if (from >= 0)
			text << "  (" << fCombination.sources[from].source << ")";
		fAlbumValues[a++]->SetText(text);
	}

	fTracks->Clear();
	for (size_t t = 0; t < album.tracks.size(); t++) {
		BRow* row = new BRow();
		row->SetField(new BStringField(album.tracks[t].tags.values[F_TRACK]), 0);
		int column = 1;
		for (int i = 0; i < kCombinableCount; i++) {
			Field field = kCombinable[i];
			if (IsAlbumField(field))
				continue;
			int32 from;
			BString value = CombinedValue(fCombination, t, field, fGenres, &from);
			BString text(value);
			if (from >= 0 && value != album.tracks[t].tags.values[field])
				text << "  \xc2\xb7 " << fCombination.sources[from].source[0];
			row->SetField(new BStringField(text), column++);
		}
		fTracks->AddRow(row);
	}
	std::vector<WriteJob> jobs;
	CombinationJobs(fCombination, fGenres, jobs);
	BString text;
	text.SetToFormat(B_TRANSLATE("%d tracks would change."), (int)jobs.size());
	fStatus->SetText(text);
	fWrite->SetEnabled(!fBusy && !jobs.empty());
}


void
AdvancedWindow::_Write()
{
	std::vector<WriteJob> jobs;
	CombinationJobs(fCombination, fGenres, jobs);
	if (jobs.empty())
		return;
	fBusy = true;
	fWrite->SetEnabled(false);
	fProgress->SetMaxValue(jobs.size());
	fProgress->Reset();
	fProgress->Show();
	WriteOptions options;
	options.twins = gSettings.twins;
	options.id3Version = gSettings.id3Version;
	BMessenger self(this);
	std::thread([self, jobs, options]() {
		int32 done = 0, failed = 0;
		BString firstError;
		for (const WriteJob& job : jobs) {
			BString error;
			if (ApplyJob(job, options, error) != B_OK) {
				failed++;
				if (firstError.IsEmpty())
					firstError = error;
			}
			BMessage progress(kWriteProgress);
			progress.AddInt32("done", ++done);
			self.SendMessage(&progress);
		}
		BMessage finished(kWriteFinished);
		finished.AddInt32("failed", failed);
		finished.AddString("error", firstError);
		self.SendMessage(&finished);
	}).detach();
}


void
AdvancedWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kFound:
		{
			std::vector<MBRelease>* releases = NULL;
			if (message->FindPointer("releases", (void**)&releases) != B_OK)
				break;
			std::vector<MBRelease> sources(*releases);
			delete releases;
			if (sources.empty()) {
				fStatus->SetText(B_TRANSLATE("No release was found for this album."));
				break;
			}
			StartCombination(fCombination, *fAlbum, sources, fGenres);
			BString list;
			for (size_t i = 0; i < sources.size(); i++) {
				if (i > 0)
					list << "   ";
				list << (int32)(i + 1) << ". " << Describe(sources[i]);
			}
			BString note = message->GetString("note", "");
			if (!note.IsEmpty())
				list << "   " << note;
			fSources->SetText(list);
			fReady = true;
			_Setup();
			_Refresh();
			break;
		}

		case kSourcePicked:
		{
			if (!fReady)
				break;
			int32 field = message->GetInt32("field", 0);
			fCombination.choice[field] = message->GetInt32("source", SOURCE_FILE);
			fCombination.use[field] = fCombination.choice[field] != SOURCE_FILE;
			_Refresh();
			break;
		}

		case kReplaceToggled:
			for (int i = 0; i < F_COUNT; i++)
				fCombination.overwrite[i] = fReplace->Value() == B_CONTROL_ON;
			if (fReady)
				_Refresh();
			break;

		case kWriteIt:
			_Write();
			break;

		case kWriteProgress:
			fProgress->SetTo(message->GetInt32("done", 0));
			break;

		case kWriteFinished:
		{
			fBusy = false;
			fProgress->Hide();
			BMessage rescan(kMsgWorkDone);
			rescan.AddBool("keep", true);
			rescan.AddInt32("failed", message->GetInt32("failed", 0));
			rescan.AddString("error", message->GetString("error", ""));
			rescan.AddString("folder", fAlbum->folder);
			fIdentify.SendMessage(&rescan);
			fStatus->SetText(B_TRANSLATE("Written. Changes can be undone in History."));
			PostMessage(B_QUIT_REQUESTED);
			break;
		}

		default:
			BWindow::MessageReceived(message);
	}
}
