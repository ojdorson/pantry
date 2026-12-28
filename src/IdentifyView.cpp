#include "IdentifyView.h"

#include <Alert.h>
#include <Button.h>
#include <Clipboard.h>
#include <TextControl.h>
#include <Url.h>
#include <Window.h>
#include <CardLayout.h>
#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <ListView.h>
#include <Directory.h>
#include <Entry.h>
#include <MessageRunner.h>
#include <NodeMonitor.h>
#include <PopUpMenu.h>
#include <SplitView.h>
#include <Query.h>
#include <Volume.h>
#include <fs_info.h>
#include <ScrollView.h>
#include <Message.h>
#include <Path.h>
#include <StatusBar.h>
#include <StringView.h>

#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <set>
#include <thread>

#include "App.h"
#include "BackupPrompt.h"
#include "Compare.h"
#include "FieldPane.h"
#include "Lists.h"
#include "Messages.h"
#include "Matcher.h"
#include "MusicBrainz.h"
#include "QueryFile.h"
#include "Writer.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "IdentifyView"


enum {
	kTrackColumnNumber = 0,
	kTrackColumnTitle,
	kTrackColumnFirstFormat
};

static const char* const kFormatNames[] = { "FLAC", "ALAC", "WAV", "AIFF", "MP3", "AAC", "Ogg",
	"Opus" };
static const int32 kFormatCount = 8;


static int32
FormatIndex(const BString& format)
{
	static const char* const kDescriptions[] = { "FLAC", "M4A (Apple Lossless)", "WAV", "AIFF",
		"MP3", "M4A (AAC)", "Ogg Vorbis", "Opus" };
	for (int32 i = 0; i < kFormatCount; i++) {
		if (format == kDescriptions[i])
			return i;
	}
	return -1;
}


// The fields a match would change, in the tags or in the attributes.
static bool
WouldChange(const Track& track, const FieldSet& proposed, int field)
{
	return !proposed[field].IsEmpty()
		&& (!SameValue((Field)field, proposed[field], track.tags.values[field])
			|| !SameValue((Field)field, proposed[field], track.attributes.values[field]));
}


static void
ClearList(BListView* list)
{
	while (BListItem* item = list->RemoveItem((int32)0))
		delete item;
}


static BScrollView*
Scrolled(const char* name, BView* view, float em)
{
	BScrollView* scroll = new BScrollView(name, view, B_FRAME_EVENTS | B_WILL_DRAW, false, true,
		B_FANCY_BORDER);
	scroll->SetExplicitMinSize(BSize(em * 10, em * 6));
	return scroll;
}

// A release picked on the MusicBrainz site: its address is all Pantry needs.
static BString
ReleaseIdIn(const BString& text)
{
	int32 at = text.FindFirst("/release/");
	if (at < 0)
		return BString();
	BString id;
	text.CopyInto(id, at + 9, 36);
	if (id.Length() != 36 || id[8] != '-' || id[13] != '-' || id[18] != '-' || id[23] != '-')
		return BString();
	return id;
}


class ReleaseWindow : public BWindow {
public:
	ReleaseWindow(const BMessenger& target)
		:
		BWindow(BRect(0, 0, 10, 10), B_TRANSLATE("Use a MusicBrainz release"), B_TITLED_WINDOW,
			B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS | B_NOT_ZOOMABLE),
		fTarget(target)
	{
		fAddress = new BTextControl("address", B_TRANSLATE("Release address:"), "", NULL);
		fAddress->SetExplicitMinSize(BSize(be_plain_font->StringWidth("0") * 60, B_SIZE_UNSET));
		fUse = new BButton("use", B_TRANSLATE("Use release"), new BMessage('use_'));
		fUse->MakeDefault(true);
		BStringView* note = new BStringView("note", B_TRANSLATE("Find the album on MusicBrainz, "
			"then copy the address of its release page."));
		BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
			.SetInsets(B_USE_WINDOW_INSETS)
			.Add(note)
			.Add(fAddress)
			.AddGroup(B_HORIZONTAL)
				.AddGlue()
				.Add(new BButton("cancel", B_TRANSLATE("Cancel"), new BMessage(B_QUIT_REQUESTED)))
				.Add(fUse)
			.End()
		.End();
		fUse->SetEnabled(false);
		CenterOnScreen();
	}

	void WindowActivated(bool active)
	{
		BWindow::WindowActivated(active);
		if (!active)
			return;
		if (be_clipboard->Lock()) {
			const char* text;
			ssize_t size;
			BMessage* clip = be_clipboard->Data();
			if (clip->FindData("text/plain", B_MIME_TYPE, (const void**)&text, &size) == B_OK
				&& size < 512) {
				BString copied(text, size);
				if (!ReleaseIdIn(copied).IsEmpty())
					fAddress->SetText(copied.String());
			}
			be_clipboard->Unlock();
		}
		fUse->SetEnabled(!ReleaseIdIn(fAddress->Text()).IsEmpty());
	}

	void MessageReceived(BMessage* message)
	{
		if (message->what == 'use_') {
			BMessage use(kMsgUseRelease);
			use.AddString("id", ReleaseIdIn(fAddress->Text()));
			fTarget.SendMessage(&use);
			PostMessage(B_QUIT_REQUESTED);
		} else
			BWindow::MessageReceived(message);
		if (fUse != NULL)
			fUse->SetEnabled(!ReleaseIdIn(fAddress->Text()).IsEmpty());
	}

private:
	BMessenger	fTarget;
	BTextControl* fAddress;
	BButton*	fUse;
};



IdentifyView::IdentifyView()
	:
	BView("identify", B_WILL_DRAW),
	fCancel(false)
{
	const float em = be_plain_font->Size();

	fFolderList = new CheckList("folders", new BMessage(kMsgFolderToggled));
	fArtistList = new BListView("artists");
	fArtistList->SetSelectionMessage(new BMessage(kMsgArtistSelected));
	fAlbumList = new BListView("albums", B_MULTIPLE_SELECTION_LIST);
	fAlbumList->SetSelectionMessage(new BMessage(kMsgAlbumSelected));
	fAlbumList->SetInvocationMessage(new BMessage(kMsgShowInTracker));

	fTrackList = new BColumnListView("tracks", B_NAVIGABLE, B_FANCY_BORDER);
	fTrackList->AddColumn(new MarkedColumn("#", em * 3, em * 2, em * 6, B_ALIGN_RIGHT),
		kTrackColumnNumber);
	fTrackList->AddColumn(new MarkedColumn(B_TRANSLATE("Title"), em * 20, em * 6, em * 80),
		kTrackColumnTitle);
	for (int32 i = 0; i < kFormatCount; i++) {
		fTrackList->AddColumn(new BStringColumn(kFormatNames[i], em * 4, em * 3, em * 8,
			B_TRUNCATE_END, B_ALIGN_CENTER), kTrackColumnFirstFormat + i);
	}
	fTrackList->SetSortingEnabled(false);
	fTrackList->SetExplicitMinSize(BSize(em * 10, em * 8));
	fTrackList->SetSelectionMessage(new BMessage(kMsgTrackSelected));

	fAlbumPane = new FieldPane("albumFields", false);
	fTrackPane = new FieldPane("trackFields", true);

	fMatchLine = new BStringView("match", "");
	fMatchLine->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fMatchLine->SetTruncation(B_TRUNCATE_END);
	fMatchLine->SetExplicitMinSize(BSize(em * 4, B_SIZE_UNSET));
	fStatus = new BStringView("status", "");
	fStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fProgress = new BStatusBar("progress");
	fProgress->Hide();
	fMatchBar = new BStatusBar("matching");
	fMatchBar->Hide();

	fFoldersButton = new BButton("folderButton", B_TRANSLATE("Add/Remove" B_UTF8_ELLIPSIS),
		new BMessage(kMsgManageFolders));
	fToAttributes = new BButton("toAttributes", B_TRANSLATE("Copy tags to attributes"),
		new BMessage(kMsgToAttributes));
	fToFiles = new BButton("toFiles", B_TRANSLATE("Copy attributes to tags"),
		new BMessage(kMsgToFiles));
	fReleaseMenu = new BPopUpMenu(B_TRANSLATE("No releases yet"));
	fReleaseField = new BMenuField("release", B_TRANSLATE("Release:"), fReleaseMenu);
	fLookUp = new BButton("lookUp", B_TRANSLATE("Look up details"), new BMessage(kMsgLookUp));
	fBrowse = new BButton("browse", B_TRANSLATE("Look up in browser" B_UTF8_ELLIPSIS),
		new BMessage(kMsgBrowse));
	fApply = new BButton("apply", B_TRANSLATE("Apply match"), new BMessage(kMsgApplyMatch));
	fApply->MakeDefault(true);

	auto caption = [](const char* text) {
		BStringView* view = new BStringView(NULL, text);
		view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
		view->SetAlignment(B_ALIGN_CENTER);
		return view;
	};

	fSelection = new BView("selection", 0);
	BLayoutBuilder::Group<>(fSelection, B_VERTICAL, 0)
		.SetInsets(B_USE_WINDOW_INSETS, B_USE_SMALL_SPACING, B_USE_WINDOW_INSETS, 0)
		.AddSplit(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
			.GetSplitView(&fSelectionSplit)
			.AddGroup(B_VERTICAL, 0, 2)
				.Add(caption(B_TRANSLATE("Library folders")))
				.Add(fFolderScroll = Scrolled("foldersScroll", fFolderList, em))
				.Add(fFoldersButton)
			.End()
			.AddGroup(B_VERTICAL, 0, 3)
				.Add(caption(B_TRANSLATE("Artists")))
				.Add(Scrolled("artistsScroll", fArtistList, em))
			.End()
			.AddGroup(B_VERTICAL, 0, 4)
				.Add(caption(B_TRANSLATE("Albums")))
				.Add(Scrolled("albumsScroll", fAlbumList, em))
			.End()
		.End()
	.End();
	fSelectionSplit->SetCollapsible(false);

	fSummary = new BColumnListView("summary", B_NAVIGABLE, B_FANCY_BORDER);
	fSummary->AddColumn(new BStringColumn(B_TRANSLATE("Album"), em * 18, em * 6, em * 60,
		B_TRUNCATE_END), 0);
	fSummary->AddColumn(new BStringColumn(B_TRANSLATE("Artist"), em * 14, em * 6, em * 60,
		B_TRUNCATE_END), 1);
	fSummary->AddColumn(new BStringColumn(B_TRANSLATE("State"), em * 18, em * 6, em * 40,
		B_TRUNCATE_END), 2);
	fSummary->AddColumn(new BStringColumn(B_TRANSLATE("Proposed match"), em * 24, em * 6, em * 80,
		B_TRUNCATE_END), 3);
	fSummary->AddColumn(new BStringColumn(B_TRANSLATE("Confidence"), em * 7, em * 4, em * 12,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 4);
	fSummary->AddColumn(new BStringColumn(B_TRANSLATE("Files and release"), em * 20, em * 6,
		em * 60, B_TRUNCATE_END), 5);
	fSummary->SetSortingEnabled(false);
	fSummary->SetInvocationMessage(new BMessage(kMsgShowAlbum));
	fSummaryNote = new BStringView("summaryNote", "");
	fSummaryNote->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	BView* summaryView = new BView("summaryView", 0);
	BLayoutBuilder::Group<>(summaryView, B_VERTICAL, B_USE_SMALL_SPACING)
		.Add(fSummaryNote)
		.Add(fSummary)
	.End();

	BSplitView* bottomSplit;
	BView* editor = new BView("editor", 0);
	BLayoutBuilder::Group<>(editor, B_VERTICAL, B_USE_SMALL_SPACING)
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
			.Add(fReleaseField)
			.Add(fMatchLine)
			.Add(fAlbumPane)
		.End()
		.AddSplit(B_HORIZONTAL, B_USE_DEFAULT_SPACING, 5)
			.GetSplitView(&bottomSplit)
			.Add(fTrackList)
			.Add(fTrackPane, 5)
		.End()
	.End();

	BView* cards = new BView("cards", 0);
	fCards = new BCardLayout();
	cards->SetLayout(fCards);
	fCards->AddView(editor);
	fCards->AddView(summaryView);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(cards)
		.AddGroup(B_HORIZONTAL)
			.Add(fStatus)
			.Add(fProgress)
			.Add(fMatchBar)
			.AddGlue()
			.Add(fBrowse)
			.Add(fLookUp)
			.Add(fToAttributes)
			.Add(fToFiles)
			.Add(fApply)
		.End()
	.End();
	// a pane dragged to nothing would hide its columns
	bottomSplit->SetCollapsible(false);
	_UpdateButtons();
}


IdentifyView::~IdentifyView()
{
	fCancel = true;
	for (BQuery* query : fQueries)
		delete query;
	delete fDirtyTimer;
}


void
IdentifyView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fFolderList->SetTarget(this);
	fArtistList->SetTarget(this);
	fAlbumList->SetTarget(this);
	fTrackList->SetTarget(this);
	fSummary->SetTarget(this);
	fFoldersButton->SetTarget(Window());
	fLookUp->SetTarget(this);
	fBrowse->SetTarget(this);
	fApply->SetTarget(this);
	fToAttributes->SetTarget(this);
	fToFiles->SetTarget(this);
	_RebuildFolders();
}


void
IdentifyView::_UpdateButtons()
{
	fLookUp->SetLabel(fMatching ? B_TRANSLATE("Stop looking up") : B_TRANSLATE("Look up details"));
	fBrowse->SetEnabled(!fBusy && fCurrent.get() != NULL);
	fLookUp->SetEnabled(!fBusy && (fMatching || !Picked().empty()));
	if (fCurrent.get() == NULL) {
		fApply->SetEnabled(fConfident > 0 && !fBusy);
		fToAttributes->SetEnabled(false);
		fToFiles->SetEnabled(false);
		return;
	}
	bool have = fCurrent.get() != NULL && !fBusy;
	bool proposal = have && fProposals.count(fCurrent->folder) > 0;
	fApply->SetEnabled(proposal);
	fToAttributes->SetEnabled(have && fCurrent->differing > 0);
	fToFiles->SetEnabled(have && fCurrent->differing > 0);
}


void
IdentifyView::_SetBusy(bool busy, const char* status)
{
	fBusy = busy;
	fStatus->SetText(status);
	if (busy)
		fProgress->Show();
	else
		fProgress->Hide();
	_UpdateButtons();
}


void
IdentifyView::Scan()
{
	if (fScanning || gSettings.folders.empty())
		return;
	fScanning = true;
	ClearList(fArtistList);
	ClearList(fAlbumList);
	fShown.clear();
	fArtists.clear();
	fAlbums.clear();
	fPrimaries.clear();
	fLook.clear();
	{
		std::lock_guard<std::mutex> lock(fMatchLock);
		fMatchTotal -= fMatchQueue.size();
		fMatchQueue.clear();
	}
	fProposals.clear();
	fMatchStatus.clear();
	fCurrent.reset();
	fCandidates.clear();
	fCancel = false;
	_RebuildFolders();
	_ShowDetail();
	fProgress->Reset();
	_SetBusy(true, B_TRANSLATE("Reading your library" B_UTF8_ELLIPSIS));

	std::vector<BString> folders = gSettings.folders;
	BMessenger self(this);
	std::thread([folders, self, this]() {
		int32 files = 0, albums = 0;
		bigtime_t start = system_time();
		for (const BString& folder : folders) {
			ScanReport report = ScanFolder(folder, fCancel, 4, [&](AlbumPointer album) {
				BMessage found(kMsgAlbumFound);
				found.AddPointer("album", new AlbumPointer(album));
				self.SendMessage(&found);
			});
			files += report.files;
			albums += report.albums;
		}
		BMessage done(kMsgScanDone);
		done.AddInt32("files", files);
		done.AddInt32("albums", albums);
		done.AddInt64("ms", (system_time() - start) / 1000);
		self.SendMessage(&done);
	}).detach();
}


void
IdentifyView::_Replace(const BString& folder)
{
	BMessenger self(this);
	std::thread([folder, self, this]() {
		std::atomic<bool> never(false);
		ScanReport report = ScanFolder(folder, never, 2, [&](AlbumPointer album) {
			BMessage updated(kMsgAlbumFound);
			updated.AddPointer("album", new AlbumPointer(album));
			updated.AddBool("replace", true);
			self.SendMessage(&updated);
		});
		if (report.albums == 0) {
			BMessage gone(kMsgAlbumGone);
			gone.AddString("folder", folder);
			self.SendMessage(&gone);
		}
	}).detach();
}


// One live query per volume holding the library: it reports audio files appearing and
// disappearing, wherever they are, without a watch on every folder.
void
IdentifyView::_WatchLibrary()
{
	for (BQuery* query : fQueries)
		delete query;
	fQueries.clear();
	std::set<dev_t> devices;
	for (const BString& folder : gSettings.folders) {
		dev_t device = dev_for_path(folder.String());
		if (device < 0 || !devices.insert(device).second)
			continue;
		BVolume volume(device);
		if (!volume.KnowsQuery())
			continue;
		BQuery* query = new BQuery();
		query->SetVolume(&volume);
		query->SetPredicate("BEOS:TYPE==\"audio/*\"");
		query->SetTarget(BMessenger(this));
		if (query->Fetch() == B_OK)
			fQueries.push_back(query);
		else
			delete query;
	}
}


void
IdentifyView::_RebuildFolders()
{
	ClearList(fFolderList);
	for (const BString& folder : gSettings.folders) {
		bool hidden = std::find(gSettings.hidden.begin(), gSettings.hidden.end(), folder)
			!= gSettings.hidden.end();
		BString label(BPath(folder.String()).Leaf());
		fFolderList->AddItem(new CheckItem(label.String(), !hidden));
	}
	// as wide as its longest folder name needs
	float width = 0;
	for (const BString& folder : gSettings.folders)
		width = std::max(width, fFolderList->StringWidth(BPath(folder.String()).Leaf()));
	width += be_plain_font->Size() * 2 + 12 + B_V_SCROLL_BAR_WIDTH + 6;
	fFolderScroll->SetExplicitMinSize(BSize(width, be_plain_font->Size() * 6));
	fFolderScroll->SetExplicitMaxSize(BSize(width, B_SIZE_UNLIMITED));
	fFolderScroll->InvalidateLayout();
}


bool
IdentifyView::_Visible(const Album& album) const
{
	for (const BString& root : gSettings.folders) {
		if (std::find(gSettings.hidden.begin(), gSettings.hidden.end(), root)
				!= gSettings.hidden.end())
			continue;
		BString prefix(root);
		prefix << "/";
		if (album.folder.StartsWith(prefix))
			return true;
	}
	return false;
}


static BString
ArtistOf(const Album& album)
{
	return album.artist.IsEmpty() ? BString(B_TRANSLATE("Unknown artist")) : album.artist;
}


static bool
Before(const BString& a, const BString& b)
{
	return strcasecmp(a.String(), b.String()) < 0;
}


void
IdentifyView::_RebuildArtists(bool followCurrent)
{
	BString keep;
	int32 selected = fArtistList->CurrentSelection();
	if (selected > 0 && selected - 1 < (int32)fArtists.size())
		keep = fArtists[selected - 1];
	if (followCurrent && fCurrent.get() != NULL)
		keep = ArtistOf(*fCurrent);

	fArtists.clear();
	for (const AlbumPointer& album : fPrimaries) {
		if (_Visible(*album))
			fArtists.push_back(ArtistOf(*album));
	}
	std::sort(fArtists.begin(), fArtists.end(), Before);
	fArtists.erase(std::unique(fArtists.begin(), fArtists.end(),
		[](const BString& a, const BString& b) { return strcasecmp(a.String(), b.String()) == 0; }),
		fArtists.end());

	ClearList(fArtistList);
	fArtistList->AddItem(new MarkItem(B_TRANSLATE("All Artists")));
	int32 select = 0;
	for (size_t i = 0; i < fArtists.size(); i++) {
		fArtistList->AddItem(new MarkItem(fArtists[i].String()));
		if (!keep.IsEmpty() && strcasecmp(fArtists[i].String(), keep.String()) == 0)
			select = i + 1;
	}
	_RefreshMarks();
	fArtistList->Select(select);
}


void
IdentifyView::_RebuildAlbums()
{
	int32 selected = fArtistList->CurrentSelection();
	BString artist;
	if (selected > 0 && selected - 1 < (int32)fArtists.size())
		artist = fArtists[selected - 1];
	fShown.clear();
	for (const AlbumPointer& album : fPrimaries) {
		if (_Visible(*album)
			&& (artist.IsEmpty() || strcasecmp(ArtistOf(*album).String(), artist.String()) == 0))
			fShown.push_back(album);
	}
	std::sort(fShown.begin(), fShown.end(), [&](const AlbumPointer& a, const AlbumPointer& b) {
		if (artist.IsEmpty() && strcasecmp(a->artist.String(), b->artist.String()) != 0)
			return strcasecmp(a->artist.String(), b->artist.String()) < 0;
		return strcasecmp(a->name.String(), b->name.String()) < 0;
	});

	ClearList(fAlbumList);
	fAlbumList->AddItem(new MarkItem(B_TRANSLATE("All Albums")));
	std::vector<int32> select;
	for (size_t i = 0; i < fShown.size(); i++) {
		BString label(fShown[i]->name);
		if (artist.IsEmpty() && !fShown[i]->artist.IsEmpty())
			label << " " B_UTF8_BULLET " " << fShown[i]->artist;
		fAlbumList->AddItem(new MarkItem(label.String()));
		if (!fAllAlbums && fSelectedFolders.count(fShown[i]->folder) > 0)
			select.push_back(i + 1);
	}
	_RefreshMarks();
	if (select.empty()) {
		fAllAlbums = true;
		fSelectedFolders.clear();
		select.push_back(0);
	}
	// selecting sends a message that works out the scope
	for (size_t i = 0; i < select.size(); i++)
		fAlbumList->Select(select[i], i > 0);
}


// Whether a track deserves a look: unreadable, its two sides disagree, or a match would
// change it.
bool
IdentifyView::_TrackNeedsLook(const Track& track, const Proposal* proposal, int32 index) const
{
	if (!track.readable)
		return true;
	std::vector<Difference> differences;
	FindDifferences(track, differences);
	if (!differences.empty())
		return true;
	if (proposal == NULL)
		return false;
	if (index < 0 || proposal->match[index] < 0)
		return true;
	for (int f = 0; f < F_MB_RELEASE; f++) {
		if (WouldChange(track, proposal->values[index], f))
			return true;
	}
	return false;
}


bool
IdentifyView::_NeedsLook(const Album& album) const
{
	const Proposal* proposal = NULL;
	auto found = fProposals.find(album.folder);
	if (found != fProposals.end())
		proposal = &found->second;
	for (size_t i = 0; i < album.tracks.size(); i++) {
		if (_TrackNeedsLook(album.tracks[i], proposal, i))
			return true;
	}
	for (const AlbumPointer& copy : album.copies) {
		for (size_t i = 0; i < copy->tracks.size(); i++) {
			if (_TrackNeedsLook(copy->tracks[i], proposal, CounterpartIndex(album, *copy, i)))
				return true;
		}
	}
	return false;
}


bool
IdentifyView::_Look(const AlbumPointer& album)
{
	auto found = fLook.find(album->folder);
	if (found != fLook.end())
		return found->second;
	bool look = _NeedsLook(*album);
	fLook[album->folder] = look;
	return look;
}




void
IdentifyView::_RefreshMarks()
{
	for (size_t i = 0; i < fShown.size(); i++) {
		MarkItem* item = dynamic_cast<MarkItem*>(fAlbumList->ItemAt(i + 1));
		if (item != NULL) {
			item->SetMarked(_Look(fShown[i]));
			fAlbumList->InvalidateItem(i + 1);
		}
	}
	std::set<BString> marked;
	bool any = false;
	for (const AlbumPointer& album : fPrimaries) {
		if (_Visible(*album) && _Look(album)) {
			marked.insert(ArtistOf(*album));
			any = true;
		}
	}
	for (int32 i = 0; i < fArtistList->CountItems(); i++) {
		MarkItem* item = dynamic_cast<MarkItem*>(fArtistList->ItemAt(i));
		if (item == NULL)
			continue;
		bool mark = i == 0 ? any : false;
		if (i > 0) {
			for (const BString& name : marked)
				mark = mark || strcasecmp(name.String(), fArtists[i - 1].String()) == 0;
		}
		item->SetMarked(mark);
		fArtistList->InvalidateItem(i);
	}
	if (fCurrent.get() == NULL && system_time() - fSummaryAt > 1000000)
		_ShowSummary();
}


void
IdentifyView::SelectAlbum(const BString& folder)
{
	for (const AlbumPointer& album : fPrimaries) {
		bool found = album->folder == folder;
		for (const AlbumPointer& copy : album->copies)
			found = found || copy->folder == folder;
		if (!found)
			continue;
		fCurrent = album;
		fAllAlbums = false;
		fSelectedFolders.clear();
		fSelectedFolders.insert(album->folder);
		_RebuildArtists(true);
		return;
	}
}


void
IdentifyView::SelectAlbums(const std::vector<BString>& folders)
{
	fSelectedFolders.clear();
	for (const AlbumPointer& album : fPrimaries) {
		bool found = false;
		for (const BString& folder : folders) {
			found = found || album->folder == folder;
			for (const AlbumPointer& copy : album->copies)
				found = found || copy->folder == folder;
		}
		if (found)
			fSelectedFolders.insert(album->folder);
	}
	fCurrent.reset();
	fAllAlbums = fSelectedFolders.empty();
	// no artist chosen, so every chosen album is listed
	ClearList(fArtistList);
	_RebuildArtists(false);
}


// Every field of the selected track.
void
IdentifyView::_ShowTrack()
{
	std::vector<FieldRow> rows;
	auto found = fTrackRows.find(fTrackList->CurrentSelection());
	if (found != fTrackRows.end() && fCurrent.get() != NULL) {
		int32 i = found->second;
		const Proposal* proposal = NULL;
		auto proposalFound = fProposals.find(fCurrent->folder);
		if (proposalFound != fProposals.end())
			proposal = &proposalFound->second;
		const FieldSet* values = proposal != NULL && proposal->match[i] >= 0
			? &proposal->values[i] : NULL;
		TrackRows(fCurrent->tracks[i], values, rows);
	}
	fTrackPane->SetRows(rows);
}


std::vector<AlbumPointer>
IdentifyView::Picked() const
{
	std::vector<AlbumPointer> picked;
	if (fAllAlbums)
		return fShown;
	for (const AlbumPointer& album : fShown) {
		if (fSelectedFolders.count(album->folder) > 0)
			picked.push_back(album);
	}
	return picked;
}


std::vector<AlbumPointer>
IdentifyView::Scope() const
{
	std::vector<AlbumPointer> scope;
	for (const AlbumPointer& album : Picked()) {
		scope.push_back(album);
		for (const AlbumPointer& copy : album->copies)
			scope.push_back(copy);
	}
	return scope;
}


void
IdentifyView::_ScopeChanged()
{
	if (Window() != NULL)
		Window()->PostMessage(kMsgScopeChanged);
}


// Several albums, or all: what each would become, and the confident matches to apply at once.
void
IdentifyView::_ShowSummary()
{
	fSummaryAt = system_time();
	fSummary->Clear();
	fSummaryRows.clear();
	int32 confident = 0;
	std::vector<AlbumPointer> albums = Picked();
	for (const AlbumPointer& album : albums) {
		BString state, match, verdict;
		int32 confidence = 0;
		auto proposal = fProposals.find(album->folder);
		if (proposal != fProposals.end()) {
			int32 differ = 0, missing = 0;
			for (size_t t = 0; t < album->tracks.size() && t < proposal->second.match.size(); t++) {
				if (proposal->second.match[t] < 0) {
					missing++;
					continue;
				}
				for (int f = 0; f < F_MB_RELEASE; f++) {
					if (WouldChange(album->tracks[t], proposal->second.values[t], f)) {
						differ++;
						break;
					}
				}
			}
			if (differ == 0 && missing == 0)
				verdict = B_TRANSLATE("Agree");
			else {
				verdict.SetToFormat(B_TRANSLATE("%d tracks differ"), (int)differ);
				if (missing > 0) {
					BString extra;
					extra.SetToFormat(B_TRANSLATE(", %d not on the release"), (int)missing);
					verdict << extra;
				}
			}
			confidence = proposal->second.confidence;
			match = proposal->second.release.title;
			state = confidence >= 80 ? B_TRANSLATE("Identified") : B_TRANSLATE("Needs review");
			if (confidence >= 80 && !_Settled(*album))
				confident++;
			else if (_Settled(*album))
				state = B_TRANSLATE("In sync");
		} else
			state = _MatchState(*album);
		BRow* row = new BRow();
		row->SetField(new BStringField(album->name.String()), 0);
		row->SetField(new BStringField(album->artist.String()), 1);
		row->SetField(new BStringField(state.String()), 2);
		row->SetField(new BStringField(match.String()), 3);
		BString percent;
		if (confidence > 0)
			percent << confidence << "%";
		row->SetField(new BStringField(percent), 4);
		if (album->differing > 0 && verdict.IsEmpty()) {
			verdict.SetToFormat(B_TRANSLATE("tags and attributes differ on %d"),
				(int)album->differing);
		}
		row->SetField(new BStringField(verdict), 5);
		fSummary->AddRow(row);
		fSummaryRows[row] = album->folder;
	}
	BString note;
	note.SetToFormat(B_TRANSLATE("%d albums selected. Choose one in the list above to review it "
		"track by track."), (int)albums.size());
	fSummaryNote->SetText(note);
	fApply->SetLabel(B_TRANSLATE("Apply confident matches"));
	fConfident = confident;
	_UpdateButtons();
}


void
IdentifyView::_ApplyBatch()
{
	fBatch.clear();
	for (const AlbumPointer& album : Picked()) {
		auto proposal = fProposals.find(album->folder);
		if (proposal != fProposals.end() && proposal->second.confidence >= 80
				&& !_Settled(*album))
			fBatch.push_back(album);
	}
	_NextBatch();
}


// Starts the next album of a batch that has something to write.
bool
IdentifyView::_NextBatch()
{
	while (!fBatch.empty()) {
		AlbumPointer album = fBatch.front();
		fBatch.pop_front();
		_StartWork(kMsgApplyMatch, album);
		if (fBusy)
			return true;
	}
	return false;
}


void
IdentifyView::_ShowDetail()
{
	fTrackList->Clear();
	fTrackRows.clear();
	fApply->SetLabel(B_TRANSLATE("Apply match"));
	if (fCurrent.get() == NULL) {
		fMatchLine->SetText("");
		fAlbumPane->SetRows(std::vector<FieldRow>());
		fTrackPane->SetRows(std::vector<FieldRow>());
		fCards->SetVisibleItem(1);
		_UpdateButtons();
		_ShowSummary();
		return;
	}
	fCards->SetVisibleItem((int32)0);
	const Album& album = *fCurrent;

	while (fReleaseMenu->CountItems() > 0)
		delete fReleaseMenu->RemoveItem((int32)0);
	auto candidates = fCandidates.find(album.folder);
	if (candidates == fCandidates.end()) {
		fReleaseMenu->AddItem(new BMenuItem(_MatchState(album).String(), NULL));
		fReleaseMenu->ItemAt(0)->SetEnabled(false);
		fReleaseMenu->ItemAt(0)->SetMarked(true);
	} else {
		for (size_t i = 0; i < candidates->second.size(); i++) {
			const MBRelease& release = candidates->second[i].release;
			BString label(release.title);
			label << " (";
			if (!release.date.IsEmpty())
				label << release.date << ", ";
			if (!release.country.IsEmpty())
				label << release.country << ", ";
			label << (int32)release.tracks.size() << " tracks) " << candidates->second[i].confidence
				<< "%";
			BMessage* choose = new BMessage(kMsgChooseRelease);
			choose->AddInt32("index", i);
			BMenuItem* item = new BMenuItem(label.String(), choose);
			item->SetTarget(this);
			fReleaseMenu->AddItem(item);
		}
		for (int32 i = 0; i < fReleaseMenu->CountItems(); i++) {
			BMenuItem* item = fReleaseMenu->ItemAt(i);
			BMessage* choose = item->Message();
			int32 index;
			if (choose != NULL && choose->FindInt32("index", &index) == B_OK
				&& candidates->second[index].release.id
					== fProposals[album.folder].release.id)
				item->SetMarked(true);
		}
	}
	fReleaseMenu->AddSeparatorItem();
	BMenuItem* again = new BMenuItem(B_TRANSLATE("Look up again"), new BMessage(kMsgMatchAgain));
	again->SetTarget(this);
	fReleaseMenu->AddItem(again);
	const Proposal* proposal = NULL;
	auto found = fProposals.find(album.folder);
	if (found != fProposals.end())
		proposal = &found->second;

	if (proposal != NULL) {
		BString line;
		line << ConfidenceWord(proposal->confidence) << ", " << proposal->confidence << "%. "
			<< proposal->reason;
		fMatchLine->SetText(line);
	} else {
		BString state = _MatchState(album);
		if (_Settled(album) && fMatchStatus.count(album.folder) == 0)
			state << ". " << B_TRANSLATE("Choose \"Look up again\" to compare it with MusicBrainz.");
		fMatchLine->SetText(state);
	}

	std::vector<FieldRow> albumRows;
	AlbumRows(album, proposal, albumRows);
	fAlbumPane->SetRows(albumRows);

	// which formats each track exists in, and whether any copy of it needs a look
	std::vector<uint32> formats(album.tracks.size(), 0);
	std::vector<bool> look(album.tracks.size(), false);
	uint32 present = 0;
	auto note = [&](const Track& track, int32 index) {
		int32 format = FormatIndex(track.tags.format);
		if (format >= 0) {
			formats[index] |= 1u << format;
			present |= 1u << format;
		}
		look[index] = look[index] || _TrackNeedsLook(track, proposal, index);
	};
	for (size_t i = 0; i < album.tracks.size(); i++)
		note(album.tracks[i], i);
	for (const AlbumPointer& copy : album.copies) {
		for (size_t i = 0; i < copy->tracks.size(); i++) {
			int32 index = CounterpartIndex(album, *copy, i);
			if (index >= 0)
				note(copy->tracks[i], index);
		}
	}
	for (int32 i = 0; i < kFormatCount; i++)
		fTrackList->ColumnAt(kTrackColumnFirstFormat + i)->SetVisible((present & (1u << i)) != 0);

	BRow* first = NULL;
	BRow* firstLook = NULL;
	for (size_t i = 0; i < album.tracks.size(); i++) {
		const Track& track = album.tracks[i];
		BRow* row = new BRow();
		row->SetField(new MarkedField(track.tags.values[F_TRACK], look[i]), kTrackColumnNumber);
		BString title = track.tags.values[F_TITLE];
		if (title.IsEmpty()) {
			// no title in the file: its name, shown as what it is
			title.SetToFormat(B_TRANSLATE("(no title) %s"), track.name.String());
		}
		row->SetField(new MarkedField(title, look[i]), kTrackColumnTitle);
		for (int32 f = 0; f < kFormatCount; f++) {
			row->SetField(new BStringField((formats[i] & (1u << f)) != 0 ? B_UTF8_BULLET : ""),
				kTrackColumnFirstFormat + f);
		}
		fTrackList->AddRow(row);
		fTrackRows[row] = i;
		if (first == NULL)
			first = row;
		if (firstLook == NULL && look[i])
			firstLook = row;
	}
	BRow* pick = firstLook != NULL ? firstLook : first;
	if (pick != NULL)
		fTrackList->AddToSelection(pick);
	_ShowTrack();
	_UpdateButtons();
}


// What a background job does, and the data it needs.
struct Job {
	std::vector<WriteJob>	jobs;
	WriteOptions			options;
	BString					folder;
	std::vector<BString>	copies;
};


void
IdentifyView::_StartWork(uint32 kind, AlbumPointer album)
{
	if (album.get() == NULL)
		return;

	auto proposalFound = fProposals.find(album->folder);
	Job* job = new Job;
	job->options.twins = gSettings.twins;
	job->options.id3Version = gSettings.id3Version;
	job->folder = album->folder;
	for (const AlbumPointer& copy : album->copies)
		job->copies.push_back(copy->folder);

	std::vector<const Album*> members(1, album.get());
	for (const AlbumPointer& copy : album->copies)
		members.push_back(copy.get());

	int32 conflicts = 0;
	for (const Album* member : members)
	for (size_t t = 0; t < member->tracks.size(); t++) {
		const Track& track = member->tracks[t];
		if (!track.readable)
			continue;
		// the proposal is made for the first album's tracks
		size_t i = member == album.get() ? t : (size_t)std::max(CounterpartIndex(*album, *member, t),
			(int32)0);
		bool counterpart = member == album.get() || CounterpartIndex(*album, *member, t) >= 0;
		WriteJob write;
		write.path = track.path;
		write.setState = true;
		write.confidence = -1;

		if (kind == kMsgApplyMatch) {
			if (proposalFound == fProposals.end() || !counterpart
				|| proposalFound->second.match[i] < 0)
				continue;
			const Proposal& proposal = proposalFound->second;
			const FieldSet& values = proposal.values[i];
			for (int f = 0; f < F_COUNT; f++) {
				if (values[f].IsEmpty())
					continue;
				// only what really differs is written: curly against plain quotes is not a
				// difference, and a missing second attribute name is
				if (!SameValue((Field)f, values[f], track.attributes.values[f])
					|| track.attributes.twinDiffers[f])
					write.attributes[f] = values[f];
				if (!SameValue((Field)f, values[f], track.tags.values[f]))
					write.tags[f] = values[f];
			}
			write.summary = "Identified as ";
			write.summary << proposal.release.title;
			write.status = proposal.confidence >= 80 ? "Identified" : "Needs review";
			write.confidence = proposal.confidence;
		} else {
			std::vector<Difference> differences;
			FindDifferences(track, differences);
			for (const Difference& difference : differences) {
				if (difference.origin == ORIGIN_UNKNOWN)
					conflicts++;
				if (kind == kMsgToAttributes) {
					if (difference.origin == ORIGIN_ATTRIBUTES || difference.tag.IsEmpty())
						continue;
					write.attributes[difference.field] = difference.tag;
				} else {
					if ((difference.origin == ORIGIN_TAGS && !difference.twin)
						|| difference.attribute.IsEmpty())
						continue;
					if (!difference.twin)
						write.tags[difference.field] = difference.attribute;
					write.attributes[difference.field] = difference.attribute;
				}
			}
			write.summary = kind == kMsgToAttributes ? "Attributes updated from the file"
				: "File updated from its attributes";
			write.status = "In sync";
		}
		bool any = false;
		for (int f = 0; f < F_COUNT; f++)
			any = any || !write.tags[f].IsEmpty() || !write.attributes[f].IsEmpty();
		if (any || kind == kMsgApplyMatch)
			job->jobs.push_back(write);
	}

	if (conflicts > 0) {
		BString text;
		text.SetToFormat(B_TRANSLATE("%d values were changed in both the file and its "
			"attributes since they last agreed. This will use the %s for them."), (int)conflicts,
			kind == kMsgToAttributes ? B_TRANSLATE("file's tags") : B_TRANSLATE("attributes"));
		BAlert* alert = new BAlert(B_TRANSLATE("Both sides changed"), text.String(),
			B_TRANSLATE("Cancel"), B_TRANSLATE("Continue"), NULL, B_WIDTH_AS_USUAL,
			B_WARNING_ALERT);
		alert->SetShortcut(0, B_ESCAPE);
		if (alert->Go() == 0) {
			delete job;
			return;
		}
	}
	if (job->jobs.empty()) {
		delete job;
		return;
	}

	fProgress->SetMaxValue(job->jobs.size());
	fProgress->Reset();
	_SetBusy(true, B_TRANSLATE("Writing" B_UTF8_ELLIPSIS));
	BMessenger self(this);
	std::thread([job, self]() {
		int32 done = 0, failed = 0;
		BString firstError;
		for (const WriteJob& write : job->jobs) {
			BString error;
			if (ApplyJob(write, job->options, error) != B_OK) {
				failed++;
				if (firstError.IsEmpty())
					firstError << write.path << ": " << error;
			}
			BMessage progress(kMsgWorkProgress);
			progress.AddInt32("done", ++done);
			self.SendMessage(&progress);
		}
		BMessage finished(kMsgWorkDone);
		finished.AddString("folder", job->folder);
		for (const BString& copy : job->copies)
			finished.AddString("copy", copy);
		finished.AddInt32("failed", failed);
		finished.AddString("error", firstError);
		self.SendMessage(&finished);
		delete job;
	}).detach();
}


void
IdentifyView::_QueueMatch(const AlbumPointer& album, bool first)
{
	bool start;
	{
		std::lock_guard<std::mutex> lock(fMatchLock);
		if (first)
			fMatchQueue.push_front(album);
		else
			fMatchQueue.push_back(album);
		start = !fMatching;
		fMatching = true;
	}
	fMatchTotal++;
	_ShowMatchProgress();
	if (!start)
		return;
	BMessenger self(this);
	std::thread([self, this]() {
		int busy = 0;
		for (;;) {
			AlbumPointer album;
			{
				std::lock_guard<std::mutex> lock(fMatchLock);
				if (fMatchQueue.empty()) {
					fMatching = false;
					break;
				}
				album = fMatchQueue.front();
				fMatchQueue.pop_front();
			}
			std::vector<Proposal>* proposals = new std::vector<Proposal>;
			// MusicBrainz refusing again and again: stop asking instead of crawling on
			status_t status = busy >= 3 ? B_BUSY : FindReleases(*album, *proposals);
			busy = status == B_BUSY ? busy + 1 : 0;
			BMessage found(kMsgMatchFound);
			found.AddString("folder", album->folder);
			found.AddInt32("status", status);
			if (status == B_OK)
				found.AddPointer("proposals", proposals);
			else
				delete proposals;
			self.SendMessage(&found);
		}
	}).detach();
}


// Identified earlier and nothing differs, so there is nothing to look up.
bool
IdentifyView::_Settled(const Album& album) const
{
	bool settled = album.differing == 0 && album.missingAttributes == 0 && album.needsReview == 0;
	for (const Track& track : album.tracks)
		settled = settled && (!track.readable || track.attributes.status == "Identified");
	return settled;
}


BString
IdentifyView::_MatchState(const Album& album)
{
	auto status = fMatchStatus.find(album.folder);
	if (status != fMatchStatus.end()) {
		if (status->second == B_ENTRY_NOT_FOUND)
			return BString(B_TRANSLATE("No match found"));
		return BString(status->second == B_BUSY
			? B_TRANSLATE("MusicBrainz is busy, try again later")
			: B_TRANSLATE("Couldn't reach MusicBrainz"));
	}
	{
		std::lock_guard<std::mutex> lock(fMatchLock);
		for (const AlbumPointer& queued : fMatchQueue) {
			if (queued->folder == album.folder)
				return BString(B_TRANSLATE("Waiting to be looked up" B_UTF8_ELLIPSIS));
		}
	}
	if (_Settled(album))
		return BString(B_TRANSLATE("Already identified and in sync"));
	return BString(fMatching ? B_TRANSLATE("Looking up" B_UTF8_ELLIPSIS)
		: B_TRANSLATE("Not looked up yet"));
}


void
IdentifyView::_QueueMatches(bool all)
{
	for (const AlbumPointer& album : fPrimaries) {
		if (!_Visible(*album) || fProposals.count(album->folder) > 0)
			continue;
		if (all || !_Settled(*album))
			_QueueMatch(album);
	}
}


BString
IdentifyView::ReleaseFor(const AlbumPointer& album) const
{
	if (album.get() == NULL)
		return BString();
	auto found = fProposals.find(album->folder);
	if (found != fProposals.end())
		return found->second.release.id;
	for (const Track& track : album->tracks) {
		if (!track.tags.values[F_MB_RELEASE].IsEmpty())
			return track.tags.values[F_MB_RELEASE];
	}
	return BString();
}


void
IdentifyView::LookUpMatches()
{
	if (fMatching) {
		std::lock_guard<std::mutex> lock(fMatchLock);
		fMatchTotal -= fMatchQueue.size();
		fMatchQueue.clear();
		return;
	}
	std::vector<AlbumPointer> wanted;
	for (const AlbumPointer& album : Picked()) {
		if (fProposals.count(album->folder) == 0)
			wanted.push_back(album);
	}
	if (wanted.empty())
		return;
	// MusicBrainz allows about one request a second: say what a big batch will cost
	if (wanted.size() > 20) {
		BString text;
		text.SetToFormat(B_TRANSLATE("Look up %d albums? MusicBrainz answers about one request a "
			"second, so this will take about %d minutes."), (int)wanted.size(),
			(int)(wanted.size() * 2 / 60 + 1));
		BAlert* alert = new BAlert("lookup", text.String(), B_TRANSLATE("Cancel"),
			B_TRANSLATE("Look up"), NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
		alert->SetShortcut(0, B_ESCAPE);
		if (alert->Go() != 1)
			return;
	}
	for (const AlbumPointer& album : wanted)
		_QueueMatch(album);
}


void
IdentifyView::_ShowMatchProgress()
{
	_UpdateButtons();
	if (fMatchDone >= fMatchTotal) {
		fMatchTotal = fMatchDone = 0;
		fMatchBar->Hide();
		if (fCurrent.get() == NULL)
			_ShowSummary();
		return;
	}
	BString text;
	text.SetToFormat(B_TRANSLATE("Matching: %d of %d albums"), (int)fMatchDone + 1,
		(int)fMatchTotal);
	fMatchBar->SetMaxValue(fMatchTotal);
	fMatchBar->SetTo(fMatchDone, text.String());
	if (fMatchBar->IsHidden())
		fMatchBar->Show();
}


void
IdentifyView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgAlbumFound:
		{
			AlbumPointer* pointer;
			if (message->FindPointer("album", (void**)&pointer) != B_OK)
				break;
			AlbumPointer album = *pointer;
			delete pointer;
			bool known = false;
			for (const AlbumPointer& a : fAlbums)
				known = known || a->folder == album->folder;
			if (message->GetBool("replace", false) && known) {
				fLook.clear();
				// a match made for other files no longer fits
				auto proposal = fProposals.find(album->folder);
				bool stale = proposal != fProposals.end()
					&& proposal->second.match.size() != album->tracks.size();
				if (stale) {
					fProposals.erase(album->folder);
					fCandidates.erase(album->folder);
				}
				bool primary = false, wasCurrent = false;
				for (auto& a : fAlbums) {
					if (a->folder == album->folder) {
						album->copies = a->copies;
						a = album;
					}
				}
				for (auto& a : fPrimaries) {
					if (a->folder == album->folder) {
						wasCurrent = fCurrent.get() == a.get();
						a = album;
						primary = true;
					}
					for (auto& copy : a->copies) {
						if (copy->folder == album->folder) {
							fLook.erase(a->folder);
							copy = album;
							wasCurrent = wasCurrent || fCurrent.get() == a.get();
						}
					}
				}
				if (wasCurrent && primary)
					fCurrent = album;
				if (primary)
					_RebuildArtists(wasCurrent);
				else {
					_RefreshMarks();
					if (wasCurrent)
						_ShowDetail();
				}
			} else {
				fAlbums.push_back(album);
				AlbumPointer first;
				for (auto& candidate : fPrimaries) {
					if (album->IsCopyOf(*candidate)) {
						first = candidate;
						break;
					}
				}
				if (first.get() != NULL)
					first->copies.push_back(album);
				else {
					fPrimaries.push_back(album);
					if (!fScanning) {
						_RebuildArtists();
					} else if (fPrimaries.size() % 25 == 0)
						_RebuildArtists();
				}
				BString status;
				status.SetToFormat(B_TRANSLATE("%d albums so far"), (int)fPrimaries.size());
				fStatus->SetText(status);
			}
			break;
		}

		case kMsgScanDone:
		{
			fScanning = false;
			int32 files = message->GetInt32("files", 0);
			int32 albums = message->GetInt32("albums", 0);
			BString status;
			status.SetToFormat(B_TRANSLATE("%d files in %d albums, read in %.1f s"), (int)files,
				(int)albums, message->GetInt64("ms", 0) / 1000.0);
			_SetBusy(false, status);
			_RebuildArtists();
			_WatchLibrary();
			break;
		}

		case B_QUERY_UPDATE:
		{
			int32 opcode = message->GetInt32("opcode", 0);
			if (opcode != B_ENTRY_CREATED && opcode != B_ENTRY_REMOVED)
				break;
			node_ref directory;
			directory.device = message->GetInt32("device", -1);
			directory.node = message->GetInt64("directory", -1);
			BDirectory dir(&directory);
			BEntry entry;
			BPath path;
			if (dir.InitCheck() != B_OK || dir.GetEntry(&entry) != B_OK
				|| entry.GetPath(&path) != B_OK)
				break;
			BString folder(path.Path());
			// the discs of an album share its folder
			BString leaf(path.Leaf());
			if ((leaf.IFindFirst("Disc ") == 0 || leaf.IFindFirst("CD ") == 0)
				&& path.GetParent(&path) == B_OK)
				folder = path.Path();
			bool inLibrary = false;
			for (const BString& root : gSettings.folders) {
				BString prefix(root);
				prefix << "/";
				inLibrary = inLibrary || folder.StartsWith(prefix);
			}
			if (!inLibrary)
				break;
			fDirty.insert(folder);
			// a rip adds its files over minutes; look once it has been quiet for a while
			delete fDirtyTimer;
			fDirtyTimer = new BMessageRunner(BMessenger(this), new BMessage(kMsgLibraryChanged),
				15000000, 1);
			break;
		}

		case kMsgLibraryChanged:
		{
			delete fDirtyTimer;
			fDirtyTimer = NULL;
			std::set<BString> dirty;
			dirty.swap(fDirty);
			for (const BString& folder : dirty)
				_Replace(folder);
			break;
		}

		case kMsgAlbumGone:
		{
			BString folder = message->GetString("folder", "");
			for (size_t i = 0; i < fAlbums.size(); i++) {
				if (fAlbums[i]->folder == folder) {
					fAlbums.erase(fAlbums.begin() + i);
					break;
				}
			}
			for (size_t i = 0; i < fPrimaries.size(); i++) {
				AlbumPointer album = fPrimaries[i];
				if (album->folder == folder) {
					fPrimaries.erase(fPrimaries.begin() + i);
					if (!album->copies.empty()) {
						AlbumPointer next = album->copies.front();
						next->copies.assign(album->copies.begin() + 1, album->copies.end());
						fPrimaries.push_back(next);
					}
					break;
				}
				for (size_t j = 0; j < album->copies.size(); j++) {
					if (album->copies[j]->folder == folder) {
						album->copies.erase(album->copies.begin() + j);
						break;
					}
				}
			}
			fProposals.erase(folder);
			fCandidates.erase(folder);
			fLook.clear();
			if (fCurrent.get() != NULL && fCurrent->folder == folder)
				fCurrent.reset();
			_RebuildArtists();
			break;
		}

		case kMsgFolderToggled:
		{
			int32 index = message->GetInt32("index", -1);
			if (index < 0 || index >= (int32)gSettings.folders.size())
				break;
			const BString& folder = gSettings.folders[index];
			auto found = std::find(gSettings.hidden.begin(), gSettings.hidden.end(), folder);
			if (message->GetBool("checked", true)) {
				if (found != gSettings.hidden.end())
					gSettings.hidden.erase(found);
			} else if (found == gSettings.hidden.end())
				gSettings.hidden.push_back(folder);
			SaveSettings(gSettings);
			_RebuildArtists();
			break;
		}

		case kMsgArtistSelected:
			_RebuildAlbums();
			break;

		case kMsgAlbumSelected:
		{
			fSelectedFolders.clear();
			fAllAlbums = false;
			for (int32 i = 0, index; (index = fAlbumList->CurrentSelection(i)) >= 0; i++) {
				if (index == 0)
					fAllAlbums = true;
				else if (index - 1 < (int32)fShown.size())
					fSelectedFolders.insert(fShown[index - 1]->folder);
			}
			if (fSelectedFolders.empty())
				fAllAlbums = true;
			if (fAllAlbums)
				fSelectedFolders.clear();
			fCurrent = fSelectedFolders.size() == 1 ? Picked().front() : AlbumPointer();
			_ShowDetail();
			_ScopeChanged();
			break;
		}

		case kMsgBrowse:
		{
			if (fCurrent.get() == NULL)
				break;
			BString query(fCurrent->name);
			query << " " << fCurrent->artist;
			BString encoded;
			for (const char* c = query.String(); *c != '\0'; c++) {
				if (isalnum((unsigned char)*c))
					encoded << *c;
				else {
					char hex[4];
					snprintf(hex, sizeof(hex), "%%%02X", (unsigned char)*c);
					encoded << hex;
				}
			}
			BString address("https://musicbrainz.org/search?type=release&method=indexed&query=");
			address << encoded;
			BUrl(address.String(), false).OpenWithPreferredApplication();
			(new ReleaseWindow(BMessenger(this)))->Show();
			break;
		}

		case kMsgUseRelease:
		{
			BString id = message->GetString("id", "");
			if (fCurrent.get() == NULL || id.IsEmpty())
				break;
			AlbumPointer album = fCurrent;
			fMatchTotal++;
			_ShowMatchProgress();
			BMessenger self(this);
			std::thread([self, album, id]() {
				std::vector<Proposal>* proposals = new std::vector<Proposal>;
				MBRelease release;
				status_t status = FetchRelease(id, release);
				if (status == B_OK) {
					Proposal proposal;
					BuildProposal(*album, release, proposal);
					proposals->push_back(proposal);
				}
				BMessage found(kMsgMatchFound);
				found.AddString("folder", album->folder);
				found.AddInt32("status", status);
				if (status == B_OK)
					found.AddPointer("proposals", proposals);
				else
					delete proposals;
				self.SendMessage(&found);
			}).detach();
			break;
		}

		case kMsgMatchAgain:
			if (fCurrent.get() != NULL) {
				fProposals.erase(fCurrent->folder);
				fCandidates.erase(fCurrent->folder);
				fMatchStatus.erase(fCurrent->folder);
				fLook.erase(fCurrent->folder);
				_QueueMatch(fCurrent, true);
				_RefreshMarks();
				_ShowDetail();
			}
			break;

		case kMsgTrackSelected:
			_ShowTrack();
			break;

		case kMsgShowAlbum:
		{
			BRow* row = fSummary->CurrentSelection();
			auto found = row != NULL ? fSummaryRows.find(row) : fSummaryRows.end();
			if (found != fSummaryRows.end())
				SelectAlbum(found->second);
			break;
		}

		case kMsgShowInTracker:
		{
			AlbumPointer album = fCurrent;
			entry_ref ref;
			if (album.get() != NULL && get_ref_for_path(album->folder.String(), &ref) == B_OK)
				OpenInTracker(ref);
			break;
		}

		case kMsgMatchFound:
		{
			std::vector<Proposal>* proposals;
			status_t status = message->GetInt32("status", B_ERROR);
			BString folder = message->GetString("folder", "");
			if (status == B_OK && message->FindPointer("proposals", (void**)&proposals) == B_OK) {
				fCandidates[folder] = *proposals;
				fProposals[folder] = proposals->front();
				delete proposals;
				fMatchStatus.erase(folder);
			} else {
				fMatchStatus[folder] = status;
				if (status != B_ENTRY_NOT_FOUND)
					fMatchFailed++;
			}
			fLook.erase(folder);
			fMatchDone++;
			_ShowMatchProgress();
			_RefreshMarks();
			if (fCurrent.get() != NULL && fCurrent->folder == folder)
				_ShowDetail();
			break;
		}

		case kMsgChooseRelease:
		{
			int32 index = message->GetInt32("index", 0);
			if (fCurrent.get() == NULL)
				break;
			auto candidates = fCandidates.find(fCurrent->folder);
			if (candidates != fCandidates.end() && index < (int32)candidates->second.size()) {
				fProposals[fCurrent->folder] = candidates->second[index];
				fLook.erase(fCurrent->folder);
				_RefreshMarks();
				_ShowDetail();
			}
			break;
		}

		case kMsgApplyMatch:
		case kMsgToAttributes:
		case kMsgToFiles:
			if (fBusy)
				break;
			OfferBackup("Pantry");
			if (fCurrent.get() == NULL && message->what == kMsgApplyMatch)
				_ApplyBatch();
			else {
				// a weak match is usually someone else's album: ask before it is written
				auto proposal = fCurrent.get() != NULL ? fProposals.find(fCurrent->folder)
					: fProposals.end();
				if (message->what == kMsgApplyMatch && proposal != fProposals.end()
						&& proposal->second.confidence < 55) {
					BString text;
					text.SetToFormat(B_TRANSLATE("This match is weak (%d%%): %s by %s. "
						"It is probably a different album. Use it anyway?"),
						(int)proposal->second.confidence,
						proposal->second.release.title.String(),
						proposal->second.release.artist.String());
					BAlert* alert = new BAlert(B_TRANSLATE("Weak match"), text.String(),
						B_TRANSLATE("Cancel"), B_TRANSLATE("Use it anyway"), NULL,
						B_WIDTH_AS_USUAL, B_WARNING_ALERT);
					alert->SetShortcut(0, B_ESCAPE);
					if (alert->Go() == 0)
						break;
				}
				_StartWork(message->what, fCurrent);
			}
			break;

		case kMsgWorkProgress:
			fProgress->SetTo(message->GetInt32("done", 0));
			break;

		case kMsgWorkDone:
		{
			int32 failed = message->GetInt32("failed", 0);
			BString folder = message->GetString("folder", "");
			if (!message->GetBool("keep", false)) {
				fProposals.erase(folder);
				fCandidates.erase(folder);
			}
			if (failed > 0) {
				BString text;
				text.SetToFormat(B_TRANSLATE("%d files couldn't be changed. The first: %s"),
					(int)failed, message->GetString("error", ""));
				(new BAlert(B_TRANSLATE("Some files were left alone"), text.String(),
					B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT))->Go(NULL);
			}
			_SetBusy(false, "");
			_Replace(folder);
			BString copy;
			for (int32 i = 0; message->FindString("copy", i, &copy) == B_OK; i++)
				_Replace(copy);
			_NextBatch();
			break;
		}

		default:
			BView::MessageReceived(message);
	}
}
