#include "AlbumArtView.h"

#include <Alert.h>
#include <Bitmap.h>
#include <Button.h>
#include <GroupLayout.h>
#include <SplitView.h>
#include <NodeMonitor.h>
#include <FindDirectory.h>
#include <MenuBar.h>
#include <CheckBox.h>
#include <FilePanel.h>
#include <File.h>
#include <Path.h>
#include <Url.h>
#include <Catalog.h>
#include <Entry.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <ScrollBar.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StatusBar.h>
#include <StringView.h>
#include <TranslationUtils.h>

#include <algorithm>
#include <strings.h>
#include <ctype.h>
#include <thread>

#include "App.h"
#include "IdentifyView.h"
#include "Lists.h"
#include "Messages.h"
#include "TagIO.h"
#include "Writer.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "AlbumArtView"


const uint32 kCoversListed = 'cvLs';
const uint32 kCoverArtist = 'cvAr';
const uint32 kCoverAlbum = 'cvAl';
const uint32 kCoverLoaded = 'cvLd';
const uint32 kCoverPrevious = 'cvPv';
const uint32 kCoverNext = 'cvNx';
const uint32 kCoverUse = 'cvUs';
const uint32 kCoverProgress = 'cvPr';
const uint32 kCoverDone = 'cvDn';
const uint32 kCoverSizes = 'cvSs';
const uint32 kCoverChoose = 'cvCh';
const uint32 kCoverSearch = 'cvSr';
const uint32 kCoverSizeChosen = 'cvSz';
const uint32 kCoverKeep = 'cvKp';
const uint32 kCoverDropped = 'cvDr';
const uint32 kCoverSource = 'cvSo';

static const int32 kEdges[] = { 0, 1200, 1000, 600 };
static const int32 kEdgeCount = 4;

// a FLAC picture block is limited to 16 MB
static const off_t kLargestPicture = 16 * 1024 * 1024;


CoverDisplay::CoverDisplay()
	:
	BView("cover", B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE)
{
	SetViewUIColor(B_LIST_BACKGROUND_COLOR);
	SetExplicitMinSize(BSize(be_plain_font->Size() * 16, be_plain_font->Size() * 16));
}


CoverDisplay::~CoverDisplay()
{
	delete fBitmap;
}


void
CoverDisplay::SetBitmap(BBitmap* bitmap, const char* message)
{
	delete fBitmap;
	fBitmap = bitmap;
	fMessage = message;
	Invalidate();
}


void
CoverDisplay::MessageReceived(BMessage* message)
{
	if (message->what == B_SIMPLE_DATA && fTarget.IsValid()) {
		fTarget.SendMessage(message);
		return;
	}
	BView::MessageReceived(message);
}


void
CoverDisplay::Draw(BRect updateRect)
{
	SetHighUIColor(B_LIST_BACKGROUND_COLOR);
	FillRect(Bounds());
	if (fBitmap == NULL) {
		SetHighUIColor(B_LIST_ITEM_TEXT_COLOR);
		float width = StringWidth(fMessage.String());
		font_height height;
		GetFontHeight(&height);
		DrawString(fMessage.String(), BPoint((Bounds().Width() - width) / 2,
			Bounds().Height() / 2 + height.ascent / 2));
		return;
	}
	BRect source = fBitmap->Bounds();
	BRect area = Bounds().InsetByCopy(4, 4);
	float scale = std::min(area.Width() / source.Width(), area.Height() / source.Height());
	float width = source.Width() * scale, height = source.Height() * scale;
	BRect target(area.left + (area.Width() - width) / 2, area.top + (area.Height() - height) / 2,
		0, 0);
	target.right = target.left + width;
	target.bottom = target.top + height;
	DrawBitmap(fBitmap, source, target, B_FILTER_BITMAP_BILINEAR);
}


static BString
EdgeLabel(int32 edge, off_t size)
{
	BString label;
	if (edge == 0)
		label = B_TRANSLATE("Original size");
	else
		label.SetToFormat("%d px", (int)edge);
	if (size >= 0) {
		BString kib;
		kib.SetToFormat(" (%.1f KiB)", size / 1024.0);
		label << kib;
	}
	return label;
}


AlbumArtView::AlbumArtView(IdentifyView* identify)
	:
	BView("albumArt", B_WILL_DRAW),
	fSource(identify),
	fIdentify(identify)
{
	const float em = be_plain_font->Size();

	fSourceMenu = new BPopUpMenu("source");
	BMenuField* sourceField = new BMenuField("sourceField", B_TRANSLATE("Source:"),
		fSourceMenu);
	sourceField->MenuBar()->SetExplicitMinSize(BSize(em * 24, B_SIZE_UNSET));
	sourceField->SetExplicitMaxSize(BSize(em * 40, B_SIZE_UNSET));
	fArtistList = new BListView("artists");
	fArtistList->SetSelectionMessage(new BMessage(kCoverArtist));
	fAlbumList = new BListView("albums");
	fAlbumList->SetSelectionMessage(new BMessage(kCoverAlbum));
	auto scrolled = [&](const char* name, BListView* list) {
		BScrollView* scroll = new BScrollView(name, list, B_WILL_DRAW | B_FRAME_EVENTS, false,
			true, B_FANCY_BORDER);
		scroll->SetExplicitMinSize(BSize(em * 12, em * 5));
		return scroll;
	};

	fTitle = new BStringView("title", "");
	fTitle->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fTitle->SetAlignment(B_ALIGN_CENTER);
	fDisplay = new CoverDisplay();
	fPrevious = new BButton("previous", "\xe2\x80\xb9", new BMessage(kCoverPrevious));
	fNext = new BButton("next", "\xe2\x80\xba", new BMessage(kCoverNext));
	for (BButton* button : { fPrevious, fNext }) {
		button->SetExplicitMaxSize(BSize(em * 3, B_SIZE_UNLIMITED));
		button->SetFontSize(em * 2);
	}
	fDetails = new BStringView("details", "");
	fDetails->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fDetails->SetAlignment(B_ALIGN_CENTER);

	auto sizeField = [&](bool lossless, BPopUpMenu*& menu) {
		menu = new BPopUpMenu(lossless ? "lossless" : "lossy");
		int32 chosen = lossless ? gSettings.losslessCover : gSettings.lossyCover;
		for (int32 edge : kEdges) {
			BMessage* choose = new BMessage(kCoverSizeChosen);
			choose->AddBool("lossless", lossless);
			choose->AddInt32("edge", edge);
			BMenuItem* item = new BMenuItem(EdgeLabel(edge, -1).String(), choose);
			item->SetMarked(edge == chosen);
			menu->AddItem(item);
		}
		BMenuField* field = new BMenuField(lossless ? "losslessField" : "lossyField",
			lossless ? B_TRANSLATE("Lossless cover:") : B_TRANSLATE("Lossy cover:"), menu);
		field->MenuBar()->SetExplicitMinSize(BSize(em * 17, B_SIZE_UNSET));
		field->SetExplicitMaxSize(BSize(em * 34, B_SIZE_UNSET));
		return field;
	};
	BMenuField* losslessField = sizeField(true, fLosslessMenu);
	BMenuField* lossyField = sizeField(false, fLossyMenu);
	fSaveCover = new BCheckBox("saveCover", B_TRANSLATE("Save original in album folder"),
		new BMessage(kCoverKeep));
	fSaveCover->SetValue(gSettings.saveCover ? B_CONTROL_ON : B_CONTROL_OFF);
	fChoose = new BButton("choose", B_TRANSLATE("Choose file" B_UTF8_ELLIPSIS),
		new BMessage(kCoverChoose));
	fSearch = new BButton("search", B_TRANSLATE("Search the web" B_UTF8_ELLIPSIS),
		new BMessage(kCoverSearch));
	fUse = new BButton("use", B_TRANSLATE("Use this cover"), new BMessage(kCoverUse));
	fUse->MakeDefault(true);
	fStatus = new BStringView("status", "");
	fStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fProgress = new BStatusBar("progress");
	fProgress->Hide();

	BGroupLayout* right;
	BSplitView* split;
	BLayoutBuilder::Group<>(this, B_HORIZONTAL, 0)
		.SetInsets(B_USE_WINDOW_INSETS)
		.AddSplit(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
			.GetSplitView(&split)
			.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING, 1)
				.Add(scrolled("artistsScroll", fArtistList))
				.Add(scrolled("albumsScroll", fAlbumList), 2)
			.End()
			.AddGroup(B_VERTICAL, B_USE_DEFAULT_SPACING, 4)
				.GetLayout(&right)
				.Add(fTitle)
				.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING, 1)
					.Add(fPrevious)
					.Add(fDisplay, 1)
					.Add(fNext)
				.End()
				.Add(fDetails)
				.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
					.SetInsets(em * 7, 0, em * 7, 0)
					.AddGroup(B_HORIZONTAL)
						.Add(sourceField)
						.AddGlue()
					.End()
					.AddGroup(B_HORIZONTAL)
						.Add(losslessField)
						.AddGlue()
					.End()
					.AddGroup(B_HORIZONTAL)
						.Add(lossyField)
						.AddGlue()
					.End()
					.Add(fSaveCover)
					.AddGroup(B_HORIZONTAL)
						.Add(fChoose)
						.Add(fSearch)
						.AddGlue()
						.Add(fUse)
					.End()
					.AddGroup(B_HORIZONTAL)
						.Add(fStatus)
						.Add(fProgress)
					.End()
				.End()
			.End()
		.End();
	split->SetCollapsible(false);
	right->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fDisplay->SetTarget(BMessenger(this));
	_ShowItem();
}


void
AlbumArtView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fPrevious->SetTarget(this);
	fNext->SetTarget(this);
	fUse->SetTarget(this);
	fChoose->SetTarget(this);
	fSearch->SetTarget(this);
	fSaveCover->SetTarget(this);
	fArtistList->SetTarget(this);
	fAlbumList->SetTarget(this);
	for (BPopUpMenu* menu : { fLosslessMenu, fLossyMenu }) {
		for (int32 i = 0; i < menu->CountItems(); i++)
			menu->ItemAt(i)->SetTarget(this);
	}
}


AlbumArtView::~AlbumArtView()
{
	_StopWatching();
	delete fPanel;
}


static void
ClearList(BListView* list)
{
	while (BListItem* item = list->RemoveItem((int32)0))
		delete item;
}


static BString
ArtistOf(const Album& album)
{
	return album.artist.IsEmpty() ? BString(B_TRANSLATE("Unknown artist")) : album.artist;
}


void
AlbumArtView::Show(const AlbumPointer& current)
{
	AlbumPointer keep = fAlbum.get() != NULL ? fAlbum : current;
	if (fSource->Primaries().size() != fAlbums.size()
		|| !std::equal(fAlbums.begin(), fAlbums.end(), fSource->Primaries().begin())) {
		fAlbums = fSource->Primaries();
		_Artists(keep);
	} else if (keep.get() != fAlbum.get() && keep.get() != NULL)
		_Artists(keep);
	else
		_Load(fAlbum);
}


void
AlbumArtView::_Artists(const AlbumPointer& current)
{
	fArtists.clear();
	for (const AlbumPointer& album : fAlbums)
		fArtists.push_back(ArtistOf(*album));
	std::sort(fArtists.begin(), fArtists.end(), [](const BString& a, const BString& b) {
		return strcasecmp(a.String(), b.String()) < 0;
	});
	fArtists.erase(std::unique(fArtists.begin(), fArtists.end(),
		[](const BString& a, const BString& b) { return strcasecmp(a.String(), b.String()) == 0; }),
		fArtists.end());

	ClearList(fArtistList);
	int32 select = fArtists.empty() ? -1 : 0;
	for (size_t i = 0; i < fArtists.size(); i++) {
		fArtistList->AddItem(new MarkItem(fArtists[i].String()));
		if (current.get() != NULL
			&& strcasecmp(fArtists[i].String(), ArtistOf(*current).String()) == 0)
			select = i;
	}
	if (select >= 0)
		fArtistList->Select(select);
	_Albums(current);
}


void
AlbumArtView::_Albums(const AlbumPointer& current)
{
	int32 selected = fArtistList->CurrentSelection();
	BString artist;
	if (selected >= 0 && selected < (int32)fArtists.size())
		artist = fArtists[selected];
	fShown.clear();
	for (const AlbumPointer& album : fAlbums) {
		if (strcasecmp(ArtistOf(*album).String(), artist.String()) == 0)
			fShown.push_back(album);
	}
	std::sort(fShown.begin(), fShown.end(), [&](const AlbumPointer& a, const AlbumPointer& b) {
		return strcasecmp(a->name.String(), b->name.String()) < 0;
	});
	ClearList(fAlbumList);
	int32 select = fShown.empty() ? -1 : 0;
	for (size_t i = 0; i < fShown.size(); i++) {
		fAlbumList->AddItem(new MarkItem(fShown[i]->name.String()));
		if (current.get() == fShown[i].get())
			select = i;
	}
	fAlbumList->Select(select);
	if (select < 0)
		_Load(AlbumPointer());
}


void
AlbumArtView::_Load(const AlbumPointer& album)
{
	BString releaseID = fSource->ReleaseFor(album);
	if (album.get() == fAlbum.get() && releaseID == fRelease && !fItems.empty())
		return;
	fAlbum = album;
	fRelease = releaseID;
	fItems.clear();
	fIndex = -1;
	fGeneration++;
	_ShowItem();
	if (album.get() == NULL)
		return;

	fStatus->SetText(B_TRANSLATE("Looking for covers" B_UTF8_ELLIPSIS));
	BString firstFile;
	for (const Track& track : album->tracks) {
		if (track.readable) {
			firstFile = track.path;
			break;
		}
	}
	std::vector<BString> folders(1, album->folder);
	for (const AlbumPointer& copy : album->copies)
		folders.push_back(copy->folder);
	for (const Track& track : album->tracks) {
		BPath path(track.path.String());
		if (path.GetParent(&path) == B_OK
			&& std::find(folders.begin(), folders.end(), BString(path.Path())) == folders.end())
			folders.push_back(path.Path());
	}
	BMessenger self(this);
	int32 generation = fGeneration;
	std::thread([self, firstFile, releaseID, generation, folders]() {
		BMessage listed(kCoversListed);
		listed.AddInt32("generation", generation);
		BString embedded;
		if (!firstFile.IsEmpty() && ReadCover(firstFile.String(), embedded) == B_OK)
			listed.AddString("embedded", embedded);
		std::vector<BString> files;
		for (const BString& folder : folders)
			FolderImages(folder, files);
		for (const BString& image : files)
			listed.AddString("file", image);
		std::vector<CoverImage> images;
		status_t status = releaseID.IsEmpty() ? B_ENTRY_NOT_FOUND
			: ListCovers(releaseID, images);
		listed.AddInt32("status", status);
		for (const CoverImage& image : images) {
			listed.AddString("kind", image.kind);
			listed.AddString("original", image.original);
			listed.AddString("large", image.large);
			listed.AddString("medium", image.medium);
			listed.AddString("small", image.small);
		}
		self.SendMessage(&listed);
	}).detach();
}


void
AlbumArtView::_Select(int32 index)
{
	if (index < 0 || index >= (int32)fItems.size())
		return;
	fIndex = index;
	Item& item = fItems[index];
	if (item.path.IsEmpty()) {
		BString url = item.image.original;
		if (url.IsEmpty())
			url = item.image.large.IsEmpty() ? item.image.medium : item.image.large;
		BMessenger self(this);
		int32 generation = fGeneration;
		std::thread([self, url, index, generation]() {
			BString path;
			status_t status = CachedDownload(url, path);
			BMessage loaded(kCoverLoaded);
			loaded.AddInt32("generation", generation);
			loaded.AddInt32("index", index);
			loaded.AddInt32("status", status);
			loaded.AddString("path", path);
			self.SendMessage(&loaded);
		}).detach();
	}
	_ShowItem();
}


void
AlbumArtView::_ShowItem()
{
	fTitle->SetText(fAlbum.get() != NULL ? fAlbum->name.String() : "");
	bool have = fIndex >= 0 && fIndex < (int32)fItems.size();
	fPrevious->SetEnabled(have && fItems.size() > 1);
	fNext->SetEnabled(have && fItems.size() > 1);
	if (!have) {
		fDisplay->SetBitmap(NULL, fAlbum.get() == NULL ? B_TRANSLATE("No album selected")
			: B_TRANSLATE("No cover art found"));
		fDetails->SetText("");
		fUse->SetEnabled(false);
		while (BMenuItem* old = fSourceMenu->RemoveItem((int32)0))
			delete old;
		BMenuItem* none = new BMenuItem(B_TRANSLATE("Nothing found"), NULL);
		none->SetEnabled(false);
		fSourceMenu->AddItem(none);
		none->SetMarked(true);
		return;
	}
	const Item& item = fItems[fIndex];
	if (fSourceMenu->CountItems() != (int32)fItems.size()
		|| fSourceMenu->ItemAt(0)->Message() == NULL) {
		while (BMenuItem* old = fSourceMenu->RemoveItem((int32)0))
			delete old;
		for (size_t i = 0; i < fItems.size(); i++) {
			BMessage* choose = new BMessage(kCoverSource);
			choose->AddInt32("index", i);
			BMenuItem* entry = new BMenuItem(fItems[i].label.String(), choose);
			entry->SetTarget(this);
			fSourceMenu->AddItem(entry);
		}
	}
	if (BMenuItem* entry = fSourceMenu->ItemAt(fIndex))
		entry->SetMarked(true);
	BString details;
	BBitmap* bitmap = item.path.IsEmpty() ? NULL : BTranslationUtils::GetBitmap(item.path.String());
	if (bitmap != NULL) {
		off_t size = 0;
		BEntry(item.path.String()).GetSize(&size);
		details << (int32)(bitmap->Bounds().Width() + 1) << " \xc3\x97 "
			<< (int32)(bitmap->Bounds().Height() + 1) << " px, " << (int32)(size / 1024)
			<< " KiB";
	}
	fDisplay->SetBitmap(bitmap, B_TRANSLATE("Loading" B_UTF8_ELLIPSIS));
	fDetails->SetText(details);
	fUse->SetEnabled(!item.embedded && bitmap != NULL);
	_Sizes();
}


// How big the picture would be at each size, worked out in the background.
void
AlbumArtView::_Sizes()
{
	for (BPopUpMenu* menu : { fLosslessMenu, fLossyMenu }) {
		for (int32 i = 0; i < menu->CountItems(); i++)
			menu->ItemAt(i)->SetLabel(EdgeLabel(kEdges[i], -1).String());
	}
	if (fIndex < 0 || fIndex >= (int32)fItems.size() || fItems[fIndex].path.IsEmpty())
		return;
	BMessenger self(this);
	BString path = fItems[fIndex].path;
	int32 generation = fGeneration, index = fIndex;
	std::thread([self, path, generation, index]() {
		BMessage sizes(kCoverSizes);
		sizes.AddInt32("generation", generation);
		sizes.AddInt32("index", index);
		for (int32 edge : kEdges) {
			BString prepared;
			off_t size = -1;
			if (PrepareCover(path, edge, prepared) != B_OK
				|| BEntry(prepared.String()).GetSize(&size) != B_OK)
				size = -1;
			sizes.AddInt64("size", size);
		}
		self.SendMessage(&sizes);
	}).detach();
}


static bool
IsImageName(const BString& name)
{
	static const char* const kExtensions[] = { ".jpg", ".jpeg", ".png", ".gif", ".bmp",
		".webp", ".tif", ".tiff" };
	for (const char* extension : kExtensions) {
		if (name.Length() > (int32)strlen(extension)
			&& name.IFindLast(extension) == name.Length() - (int32)strlen(extension))
			return true;
	}
	return false;
}


void
AlbumArtView::_Watch()
{
	_StopWatching();
	BPath path;
	for (directory_which which : { B_USER_DIRECTORY, B_DESKTOP_DIRECTORY }) {
		if (find_directory(which, &path) != B_OK)
			continue;
		if (which == B_USER_DIRECTORY)
			path.Append("Downloads");
		node_ref ref;
		if (BEntry(path.Path()).GetNodeRef(&ref) == B_OK
			&& watch_node(&ref, B_WATCH_DIRECTORY, BMessenger(this)) == B_OK)
			fWatched.push_back(ref);
	}
}


void
AlbumArtView::_StopWatching()
{
	for (node_ref& ref : fWatched)
		watch_node(&ref, B_STOP_WATCHING, BMessenger(this));
	fWatched.clear();
}


void
AlbumArtView::_AddFile(const BString& path, const char* label)
{
	Item item;
	item.label = label;
	item.path = path;
	fItems.push_back(item);
	fStatus->SetText("");
	_Select(fItems.size() - 1);
}


void
AlbumArtView::_Use()
{
	if (fIndex < 0 || fAlbum.get() == NULL || fItems[fIndex].path.IsEmpty())
		return;
	const BString source = fItems[fIndex].path;
	auto chosen = [](BPopUpMenu* menu) {
		BMenuItem* marked = menu->FindMarked();
		return marked != NULL ? kEdges[menu->IndexOf(marked)] : 0;
	};
	int32 losslessEdge = chosen(fLosslessMenu), lossyEdge = chosen(fLossyMenu);

	std::vector<AlbumPointer> members(1, fAlbum);
	members.insert(members.end(), fAlbum->copies.begin(), fAlbum->copies.end());
	std::vector<std::pair<BString, bool>> paths;	// file, lossless
	std::vector<BString> copies, folders;
	for (const AlbumPointer& member : members) {
		for (const Track& track : member->tracks) {
			if (!track.readable)
				continue;
			const BString& format = track.tags.format;
			bool lossless = format.StartsWith("FLAC") || format.StartsWith("WAV")
				|| format.StartsWith("AIFF") || format.IFindFirst("Lossless") >= 0;
			paths.push_back({ track.path, lossless });
		}
		folders.push_back(member->folder);
		if (member != fAlbum)
			copies.push_back(member->folder);
	}
	if (paths.empty())
		return;

	WriteOptions options;
	options.twins = gSettings.twins;
	options.id3Version = gSettings.id3Version;
	bool keepOriginal = fSaveCover->Value() == B_CONTROL_ON;
	fProgress->SetMaxValue(paths.size());
	fProgress->Reset();
	fProgress->Show();
	fUse->SetEnabled(false);
	fStatus->SetText(B_TRANSLATE("Embedding" B_UTF8_ELLIPSIS));
	BMessenger self(this);
	BString folder = fAlbum->folder;
	std::thread([=]() {
		int32 done = 0, failed = 0;
		BString firstError, lossless, lossy;
		status_t status = PrepareCover(source, losslessEdge, lossless);
		if (status == B_OK)
			status = PrepareCover(source, lossyEdge, lossy);
		if (status != B_OK) {
			failed = paths.size();
			firstError = "the picture couldn't be converted";
		} else {
			for (const auto& entry : paths) {
				WriteJob job;
				job.path = entry.first;
				job.cover = entry.second ? lossless : lossy;
				job.summary = "Cover art changed";
				BString error;
				if (ApplyJob(job, options, error) != B_OK) {
					failed++;
					if (firstError.IsEmpty())
						firstError << entry.first << ": " << error;
				}
				BMessage progress(kCoverProgress);
				progress.AddInt32("done", ++done);
				self.SendMessage(&progress);
			}
		}
		if (keepOriginal && status == B_OK) {
			BString original;
			if (PrepareCover(source, 0, original) == B_OK) {
				BFile input(original.String(), B_READ_ONLY);
				uint8 magic[2] = {};
				input.Read(magic, 2);
				input.Seek(0, SEEK_SET);
				const char* extension = magic[0] == 0xff ? ".jpg" : ".png";
				off_t length = 0;
				input.GetSize(&length);
				for (const BString& where : folders) {
					// a picture already there, or a file named cover, means nothing new is needed
					BPath parent;
					if (BPath(source.String()).GetParent(&parent) == B_OK && where == parent.Path())
						continue;
					std::vector<BString> there;
					FolderImages(where, there);
					bool present = false;
					for (const BString& file : there) {
						off_t size = 0;
						BString leaf(BPath(file.String()).Leaf());
						if (leaf.IFindFirst("cover.") == 0
							|| (BEntry(file.String()).GetSize(&size) == B_OK && size == length))
							present = true;
					}
					if (present)
						continue;
					BString target(where);
					target << "/cover" << extension;
					BFile output(target.String(), B_WRITE_ONLY | B_CREATE_FILE | B_FAIL_IF_EXISTS);
					char buffer[65536];
					ssize_t bytes;
					input.Seek(0, SEEK_SET);
					while (output.InitCheck() == B_OK
						&& (bytes = input.Read(buffer, sizeof(buffer))) > 0)
						output.Write(buffer, bytes);
				}
			}
		}
		BMessage finished(kCoverDone);
		finished.AddInt32("failed", failed);
		finished.AddString("error", firstError);
		self.SendMessage(&finished);

		BMessage rescan(kMsgWorkDone);
		rescan.AddString("folder", folder);
		for (const BString& copy : copies)
			rescan.AddString("copy", copy);
		rescan.AddBool("keep", true);
		rescan.AddInt32("failed", 0);
		self.SendMessage(&rescan);
	}).detach();
}


void
AlbumArtView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kCoverArtist:
			if (fArtistList->CurrentSelection() >= 0)
				_Albums(AlbumPointer());
			break;

		case kCoverAlbum:
		{
			int32 index = fAlbumList->CurrentSelection();
			if (index >= 0 && index < (int32)fShown.size())
				_Load(fShown[index]);
			break;
		}

		case kCoversListed:
		{
			if (message->GetInt32("generation", -1) != fGeneration)
				break;
			BString embedded;
			if (message->FindString("embedded", &embedded) == B_OK) {
				Item item;
				item.label = B_TRANSLATE("Found in the file tags");
				item.embedded = true;
				item.path = embedded;
				fItems.push_back(item);
			}
			BString file;
			for (int32 i = 0; message->FindString("file", i, &file) == B_OK; i++) {
				Item item;
				item.label.SetToFormat(B_TRANSLATE("Found in the album folder: %s"),
					BPath(file.String()).Leaf());
				item.path = file;
				fItems.push_back(item);
			}
			BString kind;
			for (int32 i = 0; message->FindString("kind", i, &kind) == B_OK; i++) {
				Item item;
				int32 same = 0, before = 0;
				BString other;
				for (int32 j = 0; message->FindString("kind", j, &other) == B_OK; j++) {
					if (other == kind) {
						same++;
						before += j < i;
					}
				}
				item.label.SetToFormat(B_TRANSLATE("MusicBrainz release: %s"), kind.String());
				if (same > 1)
					item.label << " (" << before + 1 << ")";
				item.image.kind = kind;
				message->FindString("original", i, &item.image.original);
				message->FindString("large", i, &item.image.large);
				message->FindString("medium", i, &item.image.medium);
				message->FindString("small", i, &item.image.small);
				fItems.push_back(item);
			}
			status_t status = message->GetInt32("status", B_OK);
			if (fItems.empty()) {
				fStatus->SetText(fRelease.IsEmpty()
					? B_TRANSLATE("No release known for this album yet. Identify it, or pick a picture yourself.")
					: status == B_ENTRY_NOT_FOUND
					? B_TRANSLATE("The Cover Art Archive has no pictures for this release.")
					: B_TRANSLATE("Couldn't reach the Cover Art Archive."));
				_ShowItem();
				break;
			}
			fStatus->SetText("");
			// the embedded picture first, unless the archive has a front cover to compare
			_Select(0);
			break;
		}

		case kCoverLoaded:
		{
			if (message->GetInt32("generation", -1) != fGeneration)
				break;
			int32 index = message->GetInt32("index", -1);
			if (index < 0 || index >= (int32)fItems.size())
				break;
			if (message->GetInt32("status", B_ERROR) == B_OK)
				fItems[index].path = message->GetString("path", "");
			if (index == fIndex)
				_ShowItem();
			break;
		}

		case kCoverPrevious:
			if (!fItems.empty())
				_Select((fIndex + fItems.size() - 1) % fItems.size());
			break;

		case kCoverNext:
			if (!fItems.empty())
				_Select((fIndex + 1) % fItems.size());
			break;

		case kCoverSizeChosen:
		{
			bool lossless = message->GetBool("lossless", true);
			int32 edge = message->GetInt32("edge", 0);
			BPopUpMenu* menu = lossless ? fLosslessMenu : fLossyMenu;
			for (int32 i = 0; i < menu->CountItems(); i++)
				menu->ItemAt(i)->SetMarked(kEdges[i] == edge);
			(lossless ? gSettings.losslessCover : gSettings.lossyCover) = edge;
			SaveSettings(gSettings);
			break;
		}

		case B_NODE_MONITOR:
		{
			int32 opcode = message->GetInt32("opcode", 0);
			if (opcode != B_ENTRY_CREATED && opcode != B_ENTRY_MOVED)
				break;
			int64 directory;
			BString name;
			if (message->FindInt64(opcode == B_ENTRY_CREATED ? "directory" : "to directory",
					&directory) != B_OK || message->FindString("name", &name) != B_OK
				|| !IsImageName(name))
				break;
			entry_ref ref(message->GetInt32("device", -1), directory, name.String());
			BString path(BPath(&ref).Path());
			BMessenger self(this);
			std::thread([self, path]() {
				// a download may still be growing
				snooze(1500000);
				off_t size = 0;
				if (BEntry(path.String()).GetSize(&size) != B_OK || size == 0)
					return;
				BMessage got(kCoverDropped);
				got.AddInt32("status", B_OK);
				got.AddString("path", path);
				self.SendMessage(&got);
			}).detach();
			break;
		}

		case kCoverSource:
			_Select(message->GetInt32("index", 0));
			break;

		case kCoverKeep:
			gSettings.saveCover = fSaveCover->Value() == B_CONTROL_ON;
			SaveSettings(gSettings);
			break;

		case kCoverSizes:
		{
			if (message->GetInt32("generation", -1) != fGeneration
				|| message->GetInt32("index", -1) != fIndex)
				break;
			for (int32 i = 0; i < kEdgeCount; i++) {
				off_t size = -1;
				message->FindInt64("size", i, &size);
				BString label = EdgeLabel(kEdges[i], size);
				fLosslessMenu->ItemAt(i)->SetLabel(label.String());
				fLossyMenu->ItemAt(i)->SetLabel(label.String());
			}
			// the menu field shows the marked item's text only when it is marked again
			for (BPopUpMenu* menu : { fLosslessMenu, fLossyMenu }) {
				if (BMenuItem* marked = menu->FindMarked())
					marked->SetMarked(true);
			}
			break;
		}

		case kCoverChoose:
		{
			if (fPanel == NULL) {
				BMessage chosen(B_REFS_RECEIVED);
				fPanel = new BFilePanel(B_OPEN_PANEL, NULL, NULL, B_FILE_NODE,
					false, &chosen);
			}
			fPanel->SetTarget(BMessenger(this));
			fPanel->Show();
			break;
		}

		case kCoverSearch:
		{
			BString query;
			if (fAlbum.get() != NULL)
				query << fAlbum->artist << " " << fAlbum->name << " album cover";
			BString encoded;
			for (const char* c = query.String(); *c != '\0'; c++) {
				if (isalnum((unsigned char)*c) || *c == '-' || *c == '.')
					encoded << *c;
				else if (*c == ' ')
					encoded << '+';
				else {
					char hex[4];
					snprintf(hex, sizeof(hex), "%%%02X", (unsigned char)*c);
					encoded << hex;
				}
			}
			BString address;
			address << "https://www.google.com/search?tbm=isch&q=";
			address << encoded;
			BUrl url(address.String(), false);
			url.OpenWithPreferredApplication(false);
			_Watch();
			fStatus->SetText(B_TRANSLATE("Save the picture you like into Downloads or onto the "
				"Desktop and it appears here. Or drag it here, or use Choose file."));
			break;
		}

		case B_REFS_RECEIVED:
		case B_SIMPLE_DATA:
		{
			entry_ref ref;
			BString address;
			if (message->FindRef("refs", &ref) == B_OK) {
				BPath path(&ref);
				_AddFile(path.Path(), BString(B_TRANSLATE("Chosen file: ")) << path.Leaf());
			} else if (message->FindString("be:url", &address) == B_OK
				&& address.StartsWith("http")) {
				BMessenger self(this);
				std::thread([self, address]() {
					BString path;
					BMessage got(kCoverDropped);
					got.AddInt32("status", CachedDownload(address, path));
					got.AddString("path", path);
					self.SendMessage(&got);
				}).detach();
			}
			break;
		}

		case kCoverDropped:
			if (message->GetInt32("status", B_ERROR) == B_OK)
				{
				BString path = message->GetString("path", "");
				_AddFile(path, BString(B_TRANSLATE("Downloaded: ")) << BPath(path.String()).Leaf());
			}
			else
				fStatus->SetText(B_TRANSLATE("Couldn't get that picture."));
			break;

		case kCoverUse:
			_Use();
			break;

		case kCoverProgress:
			fProgress->SetTo(message->GetInt32("done", 0));
			break;

		case kCoverDone:
		{
			fProgress->Hide();
			int32 failed = message->GetInt32("failed", 0);
			if (failed > 0) {
				BString text;
				text.SetToFormat(B_TRANSLATE("%d files couldn't be changed. The first: %s"),
					(int)failed, message->GetString("error", ""));
				(new BAlert(B_TRANSLATE("Cover not added"), text.String(), B_TRANSLATE("OK"),
					NULL, NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT))->Go(NULL);
				fStatus->SetText("");
			} else
				fStatus->SetText(B_TRANSLATE("Cover added to every file."));
			fUse->SetEnabled(fIndex >= 0 && !fItems[fIndex].embedded);
			break;
		}

		case kMsgWorkDone:
			fIdentify.SendMessage(message);
			break;

		default:
			BView::MessageReceived(message);
	}
}
