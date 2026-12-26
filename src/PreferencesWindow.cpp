#include "PreferencesWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <StringView.h>
#include <TabView.h>
#include <TextControl.h>
#include <OS.h>
#include <Url.h>

#include "App.h"
#include "Messages.h"
#include "Settings.h"
#include "Suite.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "PreferencesWindow"


static const uint32 kPrefRemoveFolder = 'pfRm';
static const uint32 kPrefTwins = 'pfTw';
static const uint32 kPrefId3 = 'pfId';
static const uint32 kPrefCompilations = 'pfCo';
static const uint32 kPrefToken = 'pfTk';
static const uint32 kPrefGetToken = 'pfGt';
static const uint32 kPrefGenreList = 'pfGl';


static BStringView*
Note(const char* text)
{
	BStringView* note = new BStringView("note", text);
	note->SetFont(be_plain_font);
	return note;
}


PreferencesWindow::PreferencesWindow(const BMessenger& main)
	:
	BWindow(BRect(100, 100, 500, 400), B_TRANSLATE("Pantry preferences"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS | B_NOT_ZOOMABLE),
	fMain(main)
{
	BTabView* tabs = new BTabView("tabs", B_WIDTH_FROM_LABEL);
	tabs->AddTab(_LibraryPage());
	tabs->AddTab(_WritingPage());
	tabs->AddTab(_LookupPage());
	tabs->AddTab(_GenresPage());
	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(tabs);
	CenterOnScreen();
}


BView*
PreferencesWindow::_LibraryPage()
{
	BView* page = new BView(B_TRANSLATE("Library"), 0);
	fFolders = new BListView("folders");
	fFolders->SetExplicitMinSize(BSize(be_plain_font->Size() * 30, be_plain_font->Size() * 8));
	fFolders->SetSelectionMessage(new BMessage('pfSl'));
	BButton* add = new BButton("add", B_TRANSLATE("Add folder" B_UTF8_ELLIPSIS),
		new BMessage(kMsgAddFolder));
	fRemove = new BButton("remove", B_TRANSLATE("Remove"), new BMessage(kPrefRemoveFolder));
	fRemove->SetEnabled(false);
	BLayoutBuilder::Group<>(page, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(Note(B_TRANSLATE("The folders Pantry looks after. They are shared with CD Masher "
			"and Dumbwaiter.")))
		.Add(new BScrollView("folderScroll", fFolders, 0, false, true))
		.AddGroup(B_HORIZONTAL)
			.Add(add)
			.Add(fRemove)
			.AddGlue()
		.End();
	_FillFolders();
	return page;
}


BView*
PreferencesWindow::_WritingPage()
{
	BView* page = new BView(B_TRANSLATE("Writing"), 0);
	fTwins = new BCheckBox("twins", B_TRANSLATE("Write both the Audio: and Media: attribute names"),
		new BMessage(kPrefTwins));
	fTwins->SetValue(gSettings.twins ? B_CONTROL_ON : B_CONTROL_OFF);
	BPopUpMenu* menu = new BPopUpMenu("id3");
	for (int version = 3; version <= 4; version++) {
		BMessage* choose = new BMessage(kPrefId3);
		choose->AddInt32("version", version);
		BString label;
		label.SetToFormat("ID3v2.%d", version);
		BMenuItem* item = new BMenuItem(label.String(), choose);
		item->SetMarked(gSettings.id3Version == version);
		menu->AddItem(item);
	}
	fId3 = new BMenuField("id3", B_TRANSLATE("ID3 version for new tags:"), menu);
	fCompilations = new BTextControl("compilations", B_TRANSLATE("Folder for compilations:"),
		gSettings.compilations.String(), new BMessage(kPrefCompilations));
	BLayoutBuilder::Group<>(page, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(fTwins)
		.Add(Note(B_TRANSLATE("Haiku's own apps use both names. Leave this on unless you "
			"know you don't need it.")))
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(fId3)
		.Add(Note(B_TRANSLATE("Files that already have tags keep their own version.")))
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(fCompilations)
		.AddGlue();
	return page;
}


BView*
PreferencesWindow::_LookupPage()
{
	BView* page = new BView(B_TRANSLATE("Lookup"), 0);
	fToken = new BTextControl("token", B_TRANSLATE("Discogs token:"),
		DiscogsToken().c_str(), new BMessage(kPrefToken));
	fToken->TextView()->HideTyping(true);
	BButton* get = new BButton("get", B_TRANSLATE("Get a token on Discogs" B_UTF8_ELLIPSIS),
		new BMessage(kPrefGetToken));
	BLayoutBuilder::Group<>(page, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(Note(B_TRANSLATE("MusicBrainz identifies albums and needs no setup.")))
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(Note(B_TRANSLATE("Discogs adds genre, label and catalog numbers. It needs a free "
			"token from your own Discogs account.")))
		.Add(fToken)
		.AddGroup(B_HORIZONTAL)
			.Add(get)
			.AddGlue()
		.End()
		.Add(Note(B_TRANSLATE("The token is kept in the shared MediaMise settings, so CD Masher "
			"uses it too.")))
		.AddGlue();
	return page;
}


BView*
PreferencesWindow::_GenresPage()
{
	BView* page = new BView(B_TRANSLATE("Genres"), 0);
	fGenreList = new BCheckBox("genres", B_TRANSLATE("Use the genre list for genres from lookups"),
		new BMessage(kPrefGenreList));
	fGenreList->SetValue(UseGenreList() ? B_CONTROL_ON : B_CONTROL_OFF);
	BLayoutBuilder::Group<>(page, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(fGenreList)
		.Add(Note(B_TRANSLATE("Fill gaps and Advanced tagging then write the list's names, "
			"with parents for sub-genres. The same choice applies in CD Masher.")))
		.Add(Note(B_TRANSLATE("The list and your own genres are on the Genres tab of the "
			"main window.")))
		.AddGlue();
	return page;
}


void
PreferencesWindow::_FillFolders()
{
	while (fFolders->CountItems() > 0)
		delete fFolders->RemoveItem((int32)0);
	for (const BString& folder : gSettings.folders)
		fFolders->AddItem(new BStringItem(folder.String()));
	fRemove->SetEnabled(false);
}


void
PreferencesWindow::_SaveToken()
{
	BString token(fToken->Text());
	token.Trim();
	if (token.String() != DiscogsToken())
		SaveDiscogsToken(token.String());
}


bool
PreferencesWindow::QuitRequested()
{
	_SaveToken();
	// closing only hides it, so it opens again at once; when the app is quitting, it goes
	if (find_thread(NULL) != Thread())
		return true;
	Hide();
	return false;
}


void
PreferencesWindow::WindowActivated(bool active)
{
	if (active) {
		_FillFolders();
		fGenreList->SetValue(UseGenreList() ? B_CONTROL_ON : B_CONTROL_OFF);
	} else
		_SaveToken();
}


void
PreferencesWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgAddFolder:
			fMain.SendMessage(kMsgAddFolder);
			break;

		case 'pfSl':
			fRemove->SetEnabled(fFolders->CurrentSelection() >= 0);
			break;

		case kPrefRemoveFolder:
		{
			BStringItem* item = dynamic_cast<BStringItem*>(
				fFolders->ItemAt(fFolders->CurrentSelection()));
			if (item == NULL)
				break;
			BMessage remove(kMsgRemoveFolder);
			remove.AddString("folder", item->Text());
			fMain.SendMessage(&remove);
			delete fFolders->RemoveItem(fFolders->CurrentSelection());
			fRemove->SetEnabled(false);
			break;
		}

		case kPrefTwins:
		{
			BMessage set(kMsgToggleTwins);
			set.AddBool("value", fTwins->Value() == B_CONTROL_ON);
			fMain.SendMessage(&set);
			break;
		}

		case kPrefId3:
		{
			BMessage set(kMsgId3Version);
			set.AddInt32("version", message->GetInt32("version", 3));
			fMain.SendMessage(&set);
			break;
		}

		case kPrefCompilations:
		{
			BMessage set(kMsgSetCompilations);
			BString name(fCompilations->Text());
			name.Trim();
			set.AddString("name", name);
			fMain.SendMessage(&set);
			break;
		}

		case kPrefToken:
			_SaveToken();
			break;

		case kPrefGetToken:
		{
			BUrl url("https://www.discogs.com/settings/developers", false);
			url.OpenWithPreferredApplication();
			break;
		}

		case kPrefGenreList:
			SaveUseGenreList(fGenreList->Value() == B_CONTROL_ON);
			break;

		default:
			BWindow::MessageReceived(message);
	}
}
