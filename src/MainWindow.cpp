#include "MainWindow.h"

#include <AboutWindow.h>
#include <Alert.h>
#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <FilePanel.h>
#include <LayoutBuilder.h>
#include <Menu.h>
#include <MenuBar.h>
#include <MenuItem.h>
#include <Path.h>
#include <SplitView.h>
#include <TabView.h>

#include <sys/stat.h>

#include <thread>

#include "App.h"
#include "AlbumArtView.h"
#include "FolderListWindow.h"
#include "FoldersView.h"
#include <Screen.h>

#include <algorithm>

#include "AdvancedWindow.h"
#include "DuplicatesView.h"
#include "GapView.h"
#include "VerifyView.h"
#include "GenreView.h"
#include "GenreEditor.h"
#include <MessageRunner.h>
#include "HistoryView.h"
#include "IdentifyView.h"
#include "Indexes.h"
#include "Messages.h"
#include "QueryFile.h"
#include "ReplayGainView.h"
#include "TodoView.h"
#include "Version.h"
#include "BackupPrompt.h"
#include "OfferApp.h"
#include "PreferencesWindow.h"
#include "UserGuideWindow.h"
#include "WelcomeWindow.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"


static const struct {
	const char*	name;
	const char*	predicate;
} kQueries[] = {
	{ "Pantry - needs review", "Pantry:Status==\"Needs review\"" },
	{ "Pantry - identified", "Pantry:Status==\"Identified\"" },
	{ "Pantry - low confidence", "Pantry:Confidence<80" },
};


// Tells the window when another tab is shown, so the Folders and History tabs can refresh.
class Tabs : public BTabView {
public:
	Tabs(const char* name, button_width width)
		:
		BTabView(name, width)
	{
	}

	virtual void Select(int32 index)
	{
		BTabView::Select(index);
		if (Window() != NULL)
			Window()->PostMessage(kMsgTabChanged);
	}
};


MainWindow::MainWindow()
	:
	BWindow(BRect(80, 80, 980, 700), B_TRANSLATE_SYSTEM_NAME("Pantry"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS),
	fCancelIndex(false)
{
	BMenuBar* bar = new BMenuBar("menus");
	_BuildMenus(bar);

	fIdentify = new IdentifyView();
	fArt = new AlbumArtView(fIdentify);
	fGain = new ReplayGainView(BMessenger(fIdentify));
	fFolders = new FoldersView();
	fGenres = new GenreView(BMessenger(fIdentify));
	fGaps = new GapView(BMessenger(fIdentify));
	fVerify = new VerifyView();
	fDupes = new DuplicatesView(BMessenger(fIdentify));
	fTodo = new TodoView();
	fHistory = new HistoryView();
	fAlbumTabs = new Tabs("albumTabs", B_WIDTH_FROM_LABEL);
	fAlbumTabs->AddTab(fIdentify);
	fAlbumTabs->TabAt(0)->SetLabel(B_TRANSLATE("Identify and tag"));
	fAlbumTabs->AddTab(fArt);
	fAlbumTabs->TabAt(1)->SetLabel(B_TRANSLATE("Album art"));
	fAlbumTabs->AddTab(fGain);
	fAlbumTabs->TabAt(2)->SetLabel(B_TRANSLATE("ReplayGain"));
	fAlbumTabs->AddTab(fGaps);
	fAlbumTabs->TabAt(3)->SetLabel(B_TRANSLATE("Fill gaps"));
	fAlbumTabs->AddTab(fVerify);
	fAlbumTabs->TabAt(4)->SetLabel(B_TRANSLATE("Verify rips"));
	fAlbumTabs->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	// what the tools below act on is chosen above; the other tabs cover the whole library
	fAlbumsSplit = new BSplitView(B_VERTICAL, B_USE_SMALL_SPACING);
	fAlbumsSplit->SetName(B_TRANSLATE("Albums"));
	fAlbumsSplit->AddChild(fIdentify->Selection(), gSettings.weights[3]);
	fAlbumsSplit->AddChild(fAlbumTabs, gSettings.weights[4]);
	fAlbumsSplit->SetCollapsible(false);
	fIdentify->SelectionSplit()->SetItemWeight(0, gSettings.weights[0], false);
	fIdentify->SelectionSplit()->SetItemWeight(1, gSettings.weights[1], false);
	fIdentify->SelectionSplit()->SetItemWeight(2, gSettings.weights[2], false);

	fTabs = new Tabs("tabs", B_WIDTH_FROM_LABEL);
	fTabs->AddTab(fAlbumsSplit);
	fTodo->SetName(B_TRANSLATE("To do"));
	fTabs->AddTab(fTodo);
	fGenres->SetName(B_TRANSLATE("Library"));
	GenreEditor* genreTabs = new GenreEditor(BMessenger(this), kMsgGenresChanged, false);
	genreTabs->SetName(B_TRANSLATE("Genres"));
	genreTabs->AddTab(fGenres);
	fTabs->AddTab(genreTabs);
	fDupes->SetName(B_TRANSLATE("Duplicates"));
	fTabs->AddTab(fDupes);
	fFolders->SetName(B_TRANSLATE("Folders"));
	fTabs->AddTab(fFolders);
	fHistory->SetName(B_TRANSLATE("History"));
	fTabs->AddTab(fHistory);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(bar)
		.Add(fTabs)
	.End();

	// the tab view's width comes from its labels, which would keep the window narrow
	fTabs->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	GetLayout()->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	BScreen screen(this);
	if (gSettings.frame.IsValid() && screen.Frame().Contains(gSettings.frame.LeftTop())) {
		MoveTo(gSettings.frame.LeftTop());
		ResizeTo(std::min(gSettings.frame.Width(), screen.Frame().Width() - 20),
			std::min(gSettings.frame.Height(), screen.Frame().Height() - 40));
	} else {
		ResizeTo(std::min(be_plain_font->Size() * 90, screen.Frame().Width() - 60),
			std::min(be_plain_font->Size() * 72, screen.Frame().Height() - 90));
		CenterOnScreen();
	}
}


MainWindow::~MainWindow()
{
	delete fPanel;
}


void
MainWindow::_BuildMenus(BMenu* bar)
{
	BMenu* app = new BMenu(B_TRANSLATE("App"));
	app->AddItem(new BMenuItem(B_TRANSLATE("About Pantry"), new BMessage(B_ABOUT_REQUESTED)));
	app->AddItem(new BMenuItem(B_TRANSLATE("User Guide"), new BMessage(kMsgShowGuide), 'H'));
	app->AddSeparatorItem();
	app->AddItem(new BMenuItem(B_TRANSLATE("Preferences" B_UTF8_ELLIPSIS),
		new BMessage(kMsgShowPreferences), ','));
	app->AddItem(new BMenuItem(B_TRANSLATE("Welcome guide" B_UTF8_ELLIPSIS),
		new BMessage(kMsgShowWelcome)));
	app->AddSeparatorItem();
	app->AddItem(new BMenuItem(B_TRANSLATE("Quit"), new BMessage(B_QUIT_REQUESTED), 'Q'));
	bar->AddItem(app);

	BMenu* file = new BMenu(B_TRANSLATE("Library"));
	file->AddItem(new BMenuItem(B_TRANSLATE("Add music folder" B_UTF8_ELLIPSIS),
		new BMessage(kMsgAddFolder), 'O'));
	fFolderMenu = new BMenu(B_TRANSLATE("Remove music folder"));
	file->AddItem(fFolderMenu);
	file->AddItem(new BMenuItem(B_TRANSLATE("Rescan library"), new BMessage(kMsgRescan), 'R'));
	file->AddItem(new BMenuItem(B_TRANSLATE("Look up details"), new BMessage(kMsgLookUp), 'L'));
	file->AddItem(new BMenuItem(B_TRANSLATE("Advanced tagging" B_UTF8_ELLIPSIS),
		new BMessage(kMsgAdvanced), 'T'));
	file->AddSeparatorItem();
	file->AddItem(new BMenuItem(B_TRANSLATE("Set up indexes" B_UTF8_ELLIPSIS),
		new BMessage(kMsgSetUpIndexes)));
	BMenu* queries = new BMenu(B_TRANSLATE("Open query"));
	for (const auto& query : kQueries) {
		BMessage* open = new BMessage(kMsgOpenQuery);
		open->AddString("name", query.name);
		open->AddString("predicate", query.predicate);
		queries->AddItem(new BMenuItem(query.name, open));
	}
	file->AddItem(queries);
	file->AddSeparatorItem();
	file->AddItem(new BMenuItem(B_TRANSLATE("Open Dumbwaiter"), new BMessage(kMsgOpenDumbwaiter)));
	file->AddItem(new BMenuItem(B_TRANSLATE("Open CD Masher"), new BMessage(kMsgOpenCDMasher)));
	bar->AddItem(file);

	// menu items are rebuilt when folders change
	for (const BString& folder : gSettings.folders) {
		BMessage* remove = new BMessage(kMsgRemoveFolder);
		remove->AddString("folder", folder);
		fFolderMenu->AddItem(new BMenuItem(folder.String(), remove));
	}
}


bool
MainWindow::QuitRequested()
{
	fCancelIndex = true;
	gSettings.frame = Frame();
	for (int32 i = 0; i < 3; i++)
		gSettings.weights[i] = fIdentify->SelectionSplit()->ItemWeight(i);
	gSettings.weights[3] = fAlbumsSplit->ItemWeight((int32)0);
	gSettings.weights[4] = fAlbumsSplit->ItemWeight((int32)1);
	SaveSettings(gSettings);
	if (fFolderWindow != NULL && fFolderWindow->Lock())
		fFolderWindow->Quit();
	be_app->PostMessage(B_QUIT_REQUESTED);
	return true;
}


void
MainWindow::_AddFolder(const BMessage* message)
{
	entry_ref ref;
	for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++) {
		BPath path(&ref);
		BEntry entry(&ref, true);
		struct stat st;
		if (entry.GetStat(&st) != B_OK || !S_ISDIR(st.st_mode))
			continue;
		BString folder(path.Path());
		bool known = false;
		for (const BString& existing : gSettings.folders)
			known = known || existing == folder;
		if (known)
			continue;
		gSettings.folders.push_back(folder);
		BMessage* remove = new BMessage(kMsgRemoveFolder);
		remove->AddString("folder", folder);
		fFolderMenu->AddItem(new BMenuItem(folder.String(), remove));
	}
	SaveSettings(gSettings);
	if (!gSettings.folders.empty())
		OfferBackup("Pantry");
	if (fFolderWindow != NULL)
		fFolderWindow->Refresh();
	fTabs->Select(0);
	fIdentify->Scan();
}


void
MainWindow::_ShowTab()
{
	switch (fTabs->Selection()) {
		case 0:
			switch (fAlbumTabs->Selection()) {
				case 1:
					fArt->Show(fIdentify->Picked());
					break;
				case 2:
					fGain->Show(fIdentify->Picked(), fIdentify->Scope());
					break;
				case 3:
					fGaps->Show(fIdentify->Scope());
					break;
				case 4:
					fVerify->Show(fIdentify->Scope());
					break;
			}
			break;
		case 1:
			fTodo->Show(fIdentify->Primaries());
			break;
		case 2:
			fGenres->Show(fIdentify->Albums());
			break;
		case 3:
			fDupes->Show(fIdentify->Albums());
			break;
		case 4:
			fFolders->Preview(fIdentify->Albums());
			break;
		case 5:
			fHistory->Refresh();
			break;
	}
}


void
MainWindow::_SetUpIndexes()
{
	std::vector<BString> folders = gSettings.folders;
	BMessenger self(this);
	std::thread([folders, self]() {
		int32 added = 0, files = 0;
		for (const BString& folder : folders) {
			struct stat st;
			if (stat(folder.String(), &st) != 0 || !VolumeSupportsQueries(st.st_dev))
				continue;
			for (int32 i = 0; i < kMusicIndexCount; i++) {
				if (StateOf(st.st_dev, kMusicIndexes[i]) == INDEX_MISSING
					&& AddIndex(st.st_dev, kMusicIndexes[i]) == B_OK)
					added++;
			}
			std::atomic<bool> never(false);
			ReindexResult result = Reindex(folder.String(), BMessenger(), never);
			files += result.files;
		}
		BMessage done(kMsgIndexesDone);
		done.AddInt32("added", added);
		done.AddInt32("files", files);
		self.SendMessage(&done);
	}).detach();
}


void
MainWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgAddFolder:
			if (fPanel == NULL) {
				BMessage chosen(kMsgAddFolder + 1);
				fPanel = new BFilePanel(B_OPEN_PANEL, new BMessenger(this), NULL,
					B_DIRECTORY_NODE, true, &chosen);
				fPanel->Window()->SetTitle(B_TRANSLATE("Choose your music folder"));
			}
			fPanel->Show();
			break;

		case kMsgAddFolder + 1:
			_AddFolder(message);
			break;

		case B_REFS_RECEIVED:
		{
			// folders already in the library are sent by Dumbwaiter, for the duplicates tab
			std::vector<BString> known;
			entry_ref ref;
			bool allKnown = message->HasRef("refs");
			for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++) {
				BPath path(&ref);
				BString folder(path.Path());
				bool inside = false;
				for (const BString& root : gSettings.folders)
					inside = inside || folder.StartsWith(root);
				allKnown = allKnown && inside;
				known.push_back(folder);
			}
			if (allKnown) {
				fDupes->Focus(known);
				fTabs->Select(3);
				Activate();
			} else
				_AddFolder(message);
			break;
		}

		case kMsgRemoveFolder:
		{
			BString folder = message->GetString("folder", "");
			for (size_t i = 0; i < gSettings.folders.size(); i++) {
				if (gSettings.folders[i] == folder)
					gSettings.folders.erase(gSettings.folders.begin() + i);
			}
			BMenuItem* item = fFolderMenu->FindItem(folder.String());
			if (item != NULL) {
				fFolderMenu->RemoveItem(item);
				delete item;
			}
			for (size_t i = 0; i < gSettings.hidden.size(); i++) {
				if (gSettings.hidden[i] == folder)
					gSettings.hidden.erase(gSettings.hidden.begin() + i);
			}
			SaveSettings(gSettings);
			if (fFolderWindow != NULL)
				fFolderWindow->Refresh();
			fIdentify->Scan();
			break;
		}

		case kMsgManageFolders:
			if (fFolderWindow == NULL) {
				fFolderWindow = new FolderListWindow(BMessenger(this));
				fFolderWindow->Run();
			}
			fFolderWindow->Show();
			fFolderWindow->Activate();
			break;

		case kMsgRescan:
			fIdentify->Scan();
			break;

		case kMsgLookUp:
			fIdentify->LookUpMatches();
			break;

		case kMsgShowAlbum:
			fTabs->Select(0);
			if (message->HasInt32("tab"))
				fAlbumTabs->Select(message->GetInt32("tab", 0));
			fIdentify->SelectAlbum(message->GetString("folder", ""));
			break;

		case kMsgShowAlbums:
		{
			std::vector<BString> folders;
			BString folder;
			for (int32 i = 0; message->FindString("folder", i, &folder) == B_OK; i++)
				folders.push_back(folder);
			fTabs->Select(0);
			fAlbumTabs->Select(message->GetInt32("tab", 0));
			fIdentify->SelectAlbums(folders);
			fMeasureAfter = message->GetBool("start", false);
			break;
		}

		case kMsgTabChanged:
			_ShowTab();
			break;

		case kMsgToggleTwins:
			gSettings.twins = message->GetBool("value", !gSettings.twins);
			SaveSettings(gSettings);
			break;

		case kMsgSetCompilations:
		{
			BString name = message->GetString("name", "");
			if (!name.IsEmpty()) {
				gSettings.compilations = name;
				SaveSettings(gSettings);
			}
			break;
		}

		case kMsgShowPreferences:
			if (fPreferences == NULL)
				fPreferences = new PreferencesWindow(BMessenger(this));
			if (fPreferences->IsHidden())
				fPreferences->Show();
			fPreferences->Activate();
			break;

		case kMsgShowGuide:
			if (fGuide.IsValid())
				fGuide.SendMessage(kMsgGuideShow);
			else {
				UserGuideWindow* guide = new UserGuideWindow("Pantry", "pantry");
				fGuide = BMessenger(guide);
				guide->Show();
			}
			break;

		case kMsgId3Version:
			gSettings.id3Version = message->GetInt32("version", 3);
			SaveSettings(gSettings);
			break;

		case kMsgOpenDetail:
		{
			BString folder = message->GetString("folder", "");
			for (const AlbumPointer& album : fIdentify->Albums()) {
				if (album->folder == folder) {
					(new AdvancedWindow(album, BMessenger(fIdentify)))->Show();
					break;
				}
			}
			break;
		}

		case kMsgAdvanced:
		{
			AlbumPointer album = fIdentify->CurrentAlbum();
			if (album.get() == NULL) {
				(new BAlert("", B_TRANSLATE("Choose an album first."), B_TRANSLATE("OK")))->Go(NULL);
				break;
			}
			(new AdvancedWindow(album, BMessenger(fIdentify)))->Show();
			break;
		}

		case kMsgScopeChanged:
			// several changes arrive together when a selection is made; show the tab once
			delete fScopeRunner;
			fScopeRunner = new BMessageRunner(BMessenger(this), new BMessage(kMsgScopeSettled),
				250000, 1);
			break;

		case kMsgScopeSettled:
			delete fScopeRunner;
			fScopeRunner = NULL;
			_ShowTab();
			if (fMeasureAfter) {
				fMeasureAfter = false;
				fGain->MeasureAll();
			}
			break;

		case kMsgGenresChanged:
			_ShowTab();
			break;

		case kMsgShowWelcome:
			(new WelcomeWindow(BMessenger(this)))->Show();
			break;

		case kMsgOpenDumbwaiter:
			OpenOrInstallApp(kDumbwaiterApp);
			break;

		case kMsgOpenCDMasher:
			OpenOrInstallApp(kCDMasherApp);
			break;

		case kMsgSetUpIndexes:
			if (gSettings.folders.empty()) {
				(new BAlert("", B_TRANSLATE("Choose a music folder first."), B_TRANSLATE("OK")))
					->Go(NULL);
				break;
			}
			_SetUpIndexes();
			break;

		case kMsgIndexesDone:
		{
			BString text;
			text.SetToFormat(B_TRANSLATE("%d indexes added, %d files indexed. Queries such as "
				"\"Open query\" now find your music quickly."),
				(int)message->GetInt32("added", 0), (int)message->GetInt32("files", 0));
			(new BAlert("", text.String(), B_TRANSLATE("OK")))->Go(NULL);
			break;
		}

		case kMsgOpenQuery:
		{
			entry_ref ref;
			if (WriteQueryFile(message->GetString("name", ""), message->GetString("predicate", ""),
					ref) == B_OK)
				OpenInTracker(ref);
			break;
		}

		case B_ABOUT_REQUESTED:
		{
			BAboutWindow* about = new BAboutWindow(B_TRANSLATE_SYSTEM_NAME("Pantry"),
				"application/x-vnd.OJDorson-Pantry");
			about->AddCopyright(2026, "O. J. Dorson");
			about->SetVersion(PANTRY_VERSION);
			about->AddDescription(B_TRANSLATE("Identify, tag and organise your music library."));
			about->AddExtraInfo("development@thedorsons.com");
			about->Show();
			break;
		}

		case B_SIMPLE_DATA:
			// a folder dropped on the window joins the library
			if (message->HasRef("refs"))
				_AddFolder(message);
			break;

		default:
			BWindow::MessageReceived(message);
	}
}
