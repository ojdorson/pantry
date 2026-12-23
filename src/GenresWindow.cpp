#include "GenresWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <ListItem.h>
#include <ListView.h>
#include <Menu.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <OutlineListView.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextControl.h>

#include "Messages.h"
#include "Suite.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "GenresWindow"


static const uint32 kAddGenre = 'gwAd';
static const uint32 kRemoveGenre = 'gwRm';
static const uint32 kNameChanged = 'gwNm';
static const uint32 kPickedGenre = 'gwSl';


GenresWindow::GenresWindow(const BMessenger& changed)
	:
	BWindow(BRect(100, 100, 700, 600), B_TRANSLATE("Genres"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS | B_NOT_ZOOMABLE),
	fChanged(changed),
	fMine(UserGenres())
{
	fBuiltin = new BOutlineListView("builtin");
	fMineList = new BListView("mine");
	fMineList->SetSelectionMessage(new BMessage(kPickedGenre));

	fName = new BTextControl("name", B_TRANSLATE("New genre:"), "", new BMessage(kAddGenre));
	fName->SetModificationMessage(new BMessage(kNameChanged));
	BPopUpMenu* parents = new BPopUpMenu(B_TRANSLATE("(none)"));
	parents->AddItem(new BMenuItem(B_TRANSLATE("(none, a top-level genre)"), NULL));
	parents->ItemAt(0)->SetMarked(true);
	GenreList builtin = GenreList::Builtin();
	for (const std::string& top : builtin.TopLevel())
		parents->AddItem(new BMenuItem(top.c_str(), NULL));
	fParentField = new BMenuField("parent", B_TRANSLATE("Under:"), parents);
	fAdd = new BButton("add", B_TRANSLATE("Add"), new BMessage(kAddGenre));
	fRemove = new BButton("remove", B_TRANSLATE("Remove"), new BMessage(kRemoveGenre));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
			.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
				.Add(new BStringView("l1", B_TRANSLATE("Built in")))
				.Add(new BScrollView("builtinScroll", fBuiltin, 0, false, true))
			.End()
			.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
				.Add(new BStringView("l2", B_TRANSLATE("Yours")))
				.Add(new BScrollView("mineScroll", fMineList, 0, false, true))
				.Add(fName)
				.Add(fParentField)
				.AddGroup(B_HORIZONTAL)
					.AddGlue()
					.Add(fRemove)
					.Add(fAdd)
				.End()
			.End()
		.End()
		.Add(new BStringView("note", B_TRANSLATE(
			"Pantry writes a genre by its own name. Several genres are written sorted, "
			"separated by \"; \".")))
	.End();

	_FillBuiltin();
	_FillMine();
	_UpdateButtons();
	ResizeTo(be_plain_font->Size() * 56, be_plain_font->Size() * 36);
	CenterOnScreen();
}


void
GenresWindow::_FillBuiltin()
{
	GenreList list = GenreList::Make(fMine);
	for (const std::string& top : list.TopLevel()) {
		BStringItem* parent = new BStringItem(top.c_str());
		fBuiltin->AddItem(parent);
		for (const std::string& child : list.Children(top))
			fBuiltin->AddUnder(new BStringItem(child.c_str()), parent);
	}
	for (int32 i = 0; i < fBuiltin->FullListCountItems(); i++) {
		BListItem* item = fBuiltin->FullListItemAt(i);
		if (item != NULL && item->OutlineLevel() == 0)
			fBuiltin->Collapse(item);
	}
}


void
GenresWindow::_FillMine()
{
	while (fMineList->CountItems() > 0)
		delete fMineList->RemoveItem((int32)0);
	for (const std::string& line : fMine)
		fMineList->AddItem(new BStringItem(line.c_str()));
}


void
GenresWindow::_Save()
{
	SaveUserGenres(fMine);
	if (fChanged.IsValid())
		fChanged.SendMessage(kMsgGenresChanged);
}


void
GenresWindow::_UpdateButtons()
{
	BString name(fName->Text());
	name.Trim();
	fAdd->SetEnabled(name.Length() > 0);
	fRemove->SetEnabled(fMineList->CurrentSelection() >= 0);
}


void
GenresWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kNameChanged:
		case kPickedGenre:
			_UpdateButtons();
			break;

		case kAddGenre:
		{
			BString name(fName->Text());
			name.Trim();
			if (name.IsEmpty())
				break;
			GenreList list = GenreList::Make(fMine);
			if (!list.Canonical(name.String()).empty()) {
				// already there, under this spelling or another
				fName->SetText("");
				break;
			}
			BMenuItem* parent = fParentField->Menu()->FindMarked();
			std::string line = name.String();
			if (parent != NULL && fParentField->Menu()->IndexOf(parent) > 0)
				line = std::string(parent->Label()) + " > " + line;
			fMine.push_back(line);
			_Save();
			fName->SetText("");
			fBuiltin->MakeEmpty();
			_FillBuiltin();
			_FillMine();
			_UpdateButtons();
			break;
		}

		case kRemoveGenre:
		{
			int32 selected = fMineList->CurrentSelection();
			if (selected < 0 || selected >= (int32)fMine.size())
				break;
			fMine.erase(fMine.begin() + selected);
			_Save();
			fBuiltin->MakeEmpty();
			_FillBuiltin();
			_FillMine();
			_UpdateButtons();
			break;
		}

		default:
			BWindow::MessageReceived(message);
	}
}
