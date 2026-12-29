#include "GenreEditor.h"

#include <Button.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <LayoutBuilder.h>
#include <ListItem.h>
#include <ListView.h>
#include <Menu.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Node.h>
#include <OutlineListView.h>
#include <MessageRunner.h>
#include <PopUpMenu.h>
#include <Query.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TabView.h>
#include <TextControl.h>
#include <Volume.h>
#include <VolumeRoster.h>
#include <Window.h>

#include <algorithm>
#include <thread>

#include "Genres.h"
#include "Suite.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "GenreEditor"


static const uint32 kAddGenre = 'gwAd';
static const uint32 kRemoveGenre = 'gwRm';
static const uint32 kNameChanged = 'gwNm';
static const uint32 kPickedGenre = 'gwSl';
static const uint32 kPickedBuiltin = 'gwPb';
static const uint32 kSpellingsTyped = 'gwSp';
static const uint32 kLibraryPicked = 'gwLp';
static const uint32 kLibraryRead = 'gwLr';
static const uint32 kPickedLibraryRow = 'gwPr';
static const uint32 kAddLibraryGenre = 'gwAl';
static const uint32 kSpellingsTouched = 'gwTc';
static const uint32 kSpellingsSettled = 'gwSt';


static std::string
Trimmed(const std::string& text)
{
	size_t start = text.find_first_not_of(" \t");
	if (start == std::string::npos)
		return "";
	return text.substr(start, text.find_last_not_of(" \t") - start + 1);
}


// the name a line stands for, without its parent or spellings
static std::string
LineName(const std::string& line)
{
	std::string name = line.substr(0, line.find('='));
	size_t arrow = name.find('>');
	if (arrow != std::string::npos)
		name = name.substr(arrow + 1);
	return Trimmed(name);
}


static std::string
JoinSpellings(const std::vector<std::string>& spellings)
{
	std::string text;
	for (const std::string& spelling : spellings)
		text += (text.empty() ? "" : "; ") + spelling;
	return text;
}


// What one genre replaces: the spellings that become it, and a menu of those found in the
// person's files that no genre claims yet. Hidden while no genre is chosen.
static BStringView*
_Note(const char* name, const char* text)
{
	BStringView* view = new BStringView(name, text);
	view->SetTruncation(B_TRUNCATE_END);
	view->SetAlignment(B_ALIGN_LEFT);
	view->SetExplicitAlignment(BAlignment(B_ALIGN_LEFT, B_ALIGN_MIDDLE));
	view->SetExplicitMinSize(BSize(be_plain_font->Size() * 10, B_SIZE_UNSET));
	view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	return view;
}


static const char* const kReplacesHint = B_TRANSLATE_MARK(
	"Other spellings, separated by semicolons, become this genre.");


class GenreEditor::Spellings : public BView {
public:
	Spellings(const BMessenger& target, int32 id, bool bare = false)
		:
		BView("spellings", 0),
		fBare(bare),
		fId(id)
	{
		fField = new BTextControl("spellings", B_TRANSLATE("Replaces:"), "",
			new BMessage(kSpellingsTyped));
		fField->SetModificationMessage(new BMessage(kSpellingsTouched));
		fField->SetTarget(target);
		BPopUpMenu* menu = new BPopUpMenu(B_TRANSLATE("Choose…"), false, false);
		fLibrary = new BMenuField("library", B_TRANSLATE("In files:"), menu);
		fTarget = target;
		if (!bare) {
			BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
				.Add(fField)
				.Add(_Note("hint", B_TRANSLATE(kReplacesHint)))
				.Add(fLibrary)
			.End();
		}
		fField->SetEnabled(bare);
		fLibrary->SetEnabled(bare);
	}

	BMenuField*	LibraryField() const { return fLibrary; }

	void SetGenre(const std::string& name, const std::string& spellings)
	{
		fName = name;
		fShown = spellings;
		fField->SetText(spellings.c_str());
		fField->SetEnabled(!name.empty() || fBare);
		fLibrary->SetEnabled(!name.empty() || fBare);
	}

	void SetLibrary(const std::vector<std::string>& found, bool loaded)
	{
		BMenu* menu = fLibrary->Menu();
		menu->RemoveItems(0, menu->CountItems(), true);
		if (!loaded) {
			BMenuItem* wait = new BMenuItem(B_TRANSLATE("Looking…"), NULL);
			wait->SetEnabled(false);
			menu->AddItem(wait);
			return;
		}
		if (found.empty()) {
			BMenuItem* none = new BMenuItem(B_TRANSLATE("Nothing left to convert"), NULL);
			none->SetEnabled(false);
			menu->AddItem(none);
			return;
		}
		BMenu* group = menu;
		char letter = 0;
		for (const std::string& spelling : found) {
			BMessage* pick = new BMessage(kLibraryPicked);
			pick->AddString("spelling", spelling.c_str());
			pick->AddInt32("box", fId);
			if (found.size() > 30) {
				char first = spelling.empty() ? '#' : (char)toupper((unsigned char)spelling[0]);
				if (!isalpha((unsigned char)first))
					first = '#';
				if (first != letter) {
					letter = first;
					group = new BMenu(std::string(1, first).c_str());
					menu->AddItem(group);
				}
			}
			group->AddItem(new BMenuItem(spelling.c_str(), pick));
		}
		BHandler* handler = fTarget.Target(NULL);
		for (int32 i = 0; i < menu->CountItems(); i++) {
			BMenuItem* item = menu->ItemAt(i);
			if (item->Submenu() != NULL)
				item->Submenu()->SetTargetForItems(handler);
			else
				item->SetTarget(handler);
		}

	}

	const std::string&	Genre() const { return fName; }
	bool				Edited() const { return !fName.empty() && fShown != fField->Text(); }
	void				Shown(const std::string& text) { fShown = text; }
	BTextControl*		Field() const { return fField; }

private:
	BTextControl*	fField;
	BMenuField*		fLibrary;
	BMessenger		fTarget;
	bool			fBare;
	std::string		fName;
	std::string		fShown;
	int32			fId;
};


GenreEditor::GenreEditor(const BMessenger& target, uint32 changed, bool libraryTab)
	:
	BView("genres", B_WILL_DRAW),
	fTarget(target),
	fChanged(changed),
	fMine(UserGenres()),
	fLibraryLoaded(false),
	fTyping(NULL),
	fLibraryRows(NULL),
	fAddFromLibrary(NULL)
{
	BMessenger self(this);
	fBuiltin = new BOutlineListView("builtin");
	fBuiltin->SetSelectionMessage(new BMessage(kPickedBuiltin));
	fMineList = new BListView("mine");
	fMineList->SetSelectionMessage(new BMessage(kPickedGenre));
	fBuiltinSpellings = new Spellings(self, 0);
	fMineSpellings = new Spellings(self, 1, true);

	fName = new BTextControl("name", B_TRANSLATE("New genre:"), "", NULL);
	fName->SetModificationMessage(new BMessage(kNameChanged));
	fName->SetExplicitMinSize(BSize(be_plain_font->Size() * 8, B_SIZE_UNSET));
	fName->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	BPopUpMenu* parents = new BPopUpMenu(B_TRANSLATE("(none)"));
	parents->AddItem(new BMenuItem(B_TRANSLATE("(none, a top-level genre)"), NULL));
	parents->ItemAt(0)->SetMarked(true);
	GenreList builtin = GenreList::Builtin();
	for (const std::string& top : builtin.TopLevel())
		parents->AddItem(new BMenuItem(top.c_str(), NULL));
	fParentField = new BMenuField("parent", B_TRANSLATE("Sub-genre of:"), parents);
	fAdd = new BButton("add", B_TRANSLATE("Add"), new BMessage(kAddGenre));
	fRemove = new BButton("remove", B_TRANSLATE("Remove"), new BMessage(kRemoveGenre));

	BView* builtinTab = new BView(B_TRANSLATE("Genres"), 0);
	BLayoutBuilder::Group<>(builtinTab, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_DEFAULT_SPACING)
		.Add(new BScrollView("builtinScroll", fBuiltin, 0, false, true))
		.Add(fBuiltinSpellings)
	.End();
	BTextControl* mineField = fMineSpellings->Field();
	BLayoutItem* nameItem = fName->CreateTextViewLayoutItem();
	BLayoutItem* mineItem = mineField->CreateTextViewLayoutItem();
	for (BLayoutItem* item : { nameItem, mineItem }) {
		item->SetExplicitMinSize(BSize(be_plain_font->Size() * 12, B_SIZE_UNSET));
		item->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	}
	fName->SetAlignment(B_ALIGN_RIGHT, B_ALIGN_LEFT);
	mineField->SetAlignment(B_ALIGN_RIGHT, B_ALIGN_LEFT);
	fParentField->SetAlignment(B_ALIGN_RIGHT);
	BMenuField* filesField = fMineSpellings->LibraryField();
	filesField->SetAlignment(B_ALIGN_RIGHT);
	BLayoutItem* labelOne = fName->CreateLabelLayoutItem();
	BLayoutItem* labelTwo = mineField->CreateLabelLayoutItem();
	const float labelWidth = std::max(be_plain_font->StringWidth(fName->Label()),
		be_plain_font->StringWidth(mineField->Label())) + be_plain_font->Size();
	labelOne->SetExplicitMinSize(BSize(labelWidth, B_SIZE_UNSET));
	labelTwo->SetExplicitMinSize(BSize(labelWidth, B_SIZE_UNSET));
	BLayoutItem* parentItem = fParentField->CreateMenuBarLayoutItem();
	BLayoutItem* filesItem = filesField->CreateMenuBarLayoutItem();
	parentItem->SetExplicitMinSize(BSize(be_plain_font->Size() * 16, B_SIZE_UNSET));
	parentItem->SetExplicitMaxSize(BSize(be_plain_font->Size() * 16, B_SIZE_UNSET));
	filesItem->SetExplicitMinSize(BSize(be_plain_font->Size() * 11, B_SIZE_UNSET));
	filesItem->SetExplicitMaxSize(BSize(be_plain_font->Size() * 11, B_SIZE_UNSET));
	BView* mineTab = new BView(B_TRANSLATE("Custom"), 0);
	BLayoutBuilder::Group<>(mineTab, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_DEFAULT_SPACING)
		.Add(new BScrollView("mineScroll", fMineList, 0, false, true))
		.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
			.Add(labelOne)
			.Add(nameItem)
			.Add(fParentField->CreateLabelLayoutItem())
			.Add(parentItem)
		.End()
		.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
			.Add(labelTwo)
			.Add(mineItem)
			.Add(filesField->CreateLabelLayoutItem())
			.Add(filesItem)
		.End()
		.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
			.AddStrut(labelWidth)
			.Add(_Note("hint", B_TRANSLATE(kReplacesHint)))
		.End()
		.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
			.AddGlue()
			.Add(fAdd)
			.Add(fRemove)
		.End()
	.End();
	AddChild(fMineSpellings);
	fMineSpellings->Hide();
	fTabs = new BTabView("tabs");
	fTabs->AddTab(builtinTab);
	fTabs->AddTab(mineTab);
	if (libraryTab) {
		fLibraryRows = new BColumnListView("libraryRows", B_NAVIGABLE, B_FANCY_BORDER);
		fLibraryRows->AddColumn(new BStringColumn(B_TRANSLATE("In your files"),
			be_plain_font->Size() * 18, 40, 1000, B_TRUNCATE_END), 0);
		fLibraryRows->AddColumn(new BIntegerColumn(B_TRANSLATE("Files"),
			be_plain_font->Size() * 5, 30, 200, B_ALIGN_RIGHT), 1);
		fLibraryRows->AddColumn(new BStringColumn(B_TRANSLATE("Becomes"),
			be_plain_font->Size() * 20, 40, 1000, B_TRUNCATE_END), 2);
		fLibraryRows->SetSelectionMessage(new BMessage(kPickedLibraryRow));
		fAddFromLibrary = new BButton("addFromLibrary", B_TRANSLATE("Add as a genre"),
			new BMessage(kAddLibraryGenre));
		fAddFromLibrary->SetEnabled(false);
		BView* libraryView = new BView(B_TRANSLATE("Library"), 0);
		BLayoutBuilder::Group<>(libraryView, B_VERTICAL, B_USE_DEFAULT_SPACING)
			.SetInsets(B_USE_DEFAULT_SPACING)
			.Add(_Note("libraryNote", B_TRANSLATE(
				"Every genre spelling in your files, and the genre it becomes.")))
			.Add(fLibraryRows)
			.AddGroup(B_HORIZONTAL)
				.AddGlue()
				.Add(fAddFromLibrary)
			.End()
		.End();
		fTabs->AddTab(libraryView);
	}

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.Add(fTabs)
	.End();

	_FillBuiltin();
	_FillMine();
	_UpdateButtons();
}


void
GenreEditor::AttachedToWindow()
{
	BView::AttachedToWindow();
	fBuiltin->SetTarget(this);
	fMineList->SetTarget(this);
	if (fLibraryRows != NULL) {
		fLibraryRows->SetTarget(this);
		fAddFromLibrary->SetTarget(this);
	}
	fName->SetTarget(this);
	fAdd->SetTarget(this);
	fRemove->SetTarget(this);
	fParentField->Menu()->SetTargetForItems(this);
	fBuiltinSpellings->Field()->SetTarget(this);
	fMineSpellings->Field()->SetTarget(this);
	fBuiltinSpellings->SetLibrary(fLibrary, fLibraryLoaded);
	fMineSpellings->SetLibrary(fLibrary, fLibraryLoaded);
	_UpdateButtons();

	if (!fLibraryLoaded) {
		// the genres in the person's files, which takes a while on a big library
		BMessenger self(this);
		std::thread([self]() {
			std::map<std::string, std::pair<std::string, int32>> found;	// lower case -> as written, files
			BVolumeRoster roster;
			BVolume volume;
			while (roster.GetNextVolume(&volume) == B_OK) {
				if (!volume.KnowsQuery())
					continue;
				for (const char* attribute : { "Media:Genre", "Audio:Genre" }) {
					BQuery query;
					query.SetVolume(&volume);
					BString predicate(attribute);
					predicate << "=*";
					query.SetPredicate(predicate.String());
					if (query.Fetch() != B_OK)
						continue;
					BEntry entry;
					while (query.GetNextEntry(&entry) == B_OK) {
						BNode node(&entry);
						char buffer[1024];
						ssize_t size = node.ReadAttr(attribute, B_STRING_TYPE, 0, buffer,
							sizeof(buffer) - 1);
						if (size <= 0)
							continue;
						buffer[size] = '\0';
						for (const std::string& piece : GenreList::Split(buffer)) {
							std::string lower = piece;
							for (char& c : lower)
								c = (char)tolower((unsigned char)c);
							auto& entry = found[lower];
							if (entry.first.empty())
								entry.first = piece;
							entry.second++;
						}
					}
				}
			}
			BMessage done(kLibraryRead);
			for (const auto& item : found) {
				done.AddString("spelling", item.second.first.c_str());
				done.AddInt32("files", item.second.second);
			}
			self.SendMessage(&done);
		}).detach();
	}
}


void
GenreEditor::AddTab(BView* view)
{
	fTabs->AddTab(view);
}


void
GenreEditor::_FillLibraryTab()
{
	if (fLibraryRows == NULL)
		return;
	fLibraryRows->Clear();
	GenreList list = GenreList::Make(fMine);
	for (size_t i = 0; i < fLibrary.size(); i++) {
		GenreResult result = list.Clean(fLibrary[i]);
		BRow* row = new BRow();
		row->SetField(new BStringField(fLibrary[i].c_str()), 0);
		row->SetField(new BIntegerField(i < fLibraryCounts.size() ? fLibraryCounts[i] : 0), 1);
		row->SetField(new BStringField(result.unknown.empty() ? result.value.c_str()
			: B_TRANSLATE("(not in the list)")), 2);
		fLibraryRows->AddRow(row);
	}
	if (fAddFromLibrary != NULL)
		fAddFromLibrary->SetEnabled(false);
}


void
GenreEditor::_FillBuiltin()
{
	GenreList list = GenreList::Make(fMine);
	for (const std::string& top : list.TopLevel()) {
		const GenreList builtin = GenreList::Builtin();
		if (!builtin.Has(top))
			continue;
		BStringItem* parent = new BStringItem(top.c_str());
		fBuiltin->AddItem(parent);
		for (const std::string& child : list.Children(top)) {
			if (builtin.Has(child))
				fBuiltin->AddUnder(new BStringItem(child.c_str()), parent);
		}
	}
	for (int32 i = 0; i < fBuiltin->FullListCountItems(); i++) {
		BListItem* item = fBuiltin->FullListItemAt(i);
		if (item != NULL && item->OutlineLevel() == 0)
			fBuiltin->Collapse(item);
	}
}


void
GenreEditor::_FillMine()
{
	while (fMineList->CountItems() > 0)
		delete fMineList->RemoveItem((int32)0);
	_IndexMine();
	for (int32 line : fMineLines) {
		std::string text = fMine[line].substr(0, fMine[line].find('='));
		fMineList->AddItem(new BStringItem(Trimmed(text).c_str()));
	}
}


std::string
GenreEditor::_MineName(int32 index) const
{
	if (index < 0 || index >= (int32)fMineLines.size())
		return "";
	return LineName(fMine[fMineLines[index]]);
}


int32
GenreEditor::_LineFor(const std::string& name) const
{
	for (size_t i = 0; i < fMine.size(); i++) {
		if (LineName(fMine[i]) == name)
			return (int32)i;
	}
	return -1;
}


void
GenreEditor::_Save()
{
	SaveUserGenres(fMine);
	if (fTarget.IsValid())
		fTarget.SendMessage(fChanged);
	_FillLibraryTab();
}


void
GenreEditor::_UpdateButtons()
{
	BString name(fName->Text());
	name.Trim();
	const bool selected = fMineList->CurrentSelection() >= 0;
	fAdd->SetLabel(selected ? B_TRANSLATE("New") : B_TRANSLATE("Add"));
	fAdd->SetEnabled(selected || name.Length() > 0);
	fRemove->SetEnabled(selected);
}


void
GenreEditor::_ShowSpellings(Spellings* box, const std::string& name)
{
	if (box->Genre() != name)
		_SpellingsEdited(box);
	GenreList list = GenreList::Make(fMine);
	box->SetGenre(name, name.empty() ? "" : JoinSpellings(list.Aliases(name)));
	// every spelling in the person's files except the genres themselves
	std::vector<std::string> open;
	std::vector<std::string> mine = GenreList::Split(JoinSpellings(list.Aliases(name)));
	for (const std::string& spelling : fLibrary) {
		if (list.Has(spelling) || GenreList::IsPlaceholderWord(spelling)
				|| std::find(mine.begin(), mine.end(), spelling) != mine.end())
			continue;
		open.push_back(spelling);
	}
	box->SetLibrary(open, fLibraryLoaded);
}


// what the field holds becomes the genre's own spellings; the built-in ones stay
void
GenreEditor::_SpellingsEdited(Spellings* box, bool refresh)
{
	if (!box->Edited())
		return;
	const std::string name = box->Genre();
	GenreList list = GenreList::Make(fMine);
	std::vector<std::string> builtin = list.BuiltinAliases(name);
	std::vector<std::string> extras;
	for (const std::string& spelling : GenreList::Split(box->Field()->Text())) {
		const std::string key = GenreList::Key(spelling);
		bool known = key == GenreList::Key(name);
		for (const std::string& own : builtin)
			known = known || GenreList::Key(own) == key;
		if (!known)
			extras.push_back(spelling);
	}
	int32 line = _LineFor(name);
	std::string head = name;
	if (line >= 0)
		head = Trimmed(fMine[line].substr(0, fMine[line].find('=')));
	std::string text = head + (extras.empty() ? "" : " = " + JoinSpellings(extras));
	if (line >= 0) {
		if (extras.empty() && GenreList::Builtin().Has(name))
			fMine.erase(fMine.begin() + line);
		else
			fMine[line] = text;
	} else if (!extras.empty())
		fMine.push_back(text);
	_Save();
	_IndexMine();
	// the built-in spellings can't be taken out, so they stand in the field again
	if (refresh)
		box->SetGenre(name, JoinSpellings(GenreList::Make(fMine).Aliases(name)));
	else
		box->Shown(box->Field()->Text());
}


// the custom list keeps its items; only the lines behind them move
void
GenreEditor::_IndexMine()
{
	fMineLines.clear();
	const GenreList builtin = GenreList::Builtin();
	for (size_t i = 0; i < fMine.size(); i++) {
		if (!builtin.Has(LineName(fMine[i])))
			fMineLines.push_back((int32)i);
	}
}


void
GenreEditor::DetachedFromWindow()
{
	delete fTyping;
	fTyping = NULL;
	_SpellingsEdited(fBuiltinSpellings, false);
	_SpellingsEdited(fMineSpellings, false);
	BView::DetachedFromWindow();
}


void
GenreEditor::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kNameChanged:
			_UpdateButtons();
			break;

		case kPickedBuiltin:
		{
			BStringItem* item = dynamic_cast<BStringItem*>(
				fBuiltin->ItemAt(fBuiltin->CurrentSelection()));
			_ShowSpellings(fBuiltinSpellings, item != NULL ? item->Text() : "");
			break;
		}

		case kPickedGenre:
			_UpdateButtons();
			_ShowSpellings(fMineSpellings, _MineName(fMineList->CurrentSelection()));
			break;

		case kSpellingsTouched:
		{
			// saved once typing has paused
			BMessage settled(kSpellingsSettled);
			delete fTyping;
			fTyping = new BMessageRunner(BMessenger(this), &settled, 700000, 1);
			break;
		}

		case kSpellingsSettled:
			_SpellingsEdited(fBuiltinSpellings, false);
			_SpellingsEdited(fMineSpellings, false);
			break;

		case kSpellingsTyped:
			_SpellingsEdited(fBuiltinSpellings);
			_SpellingsEdited(fMineSpellings);
			break;

		case kLibraryPicked:
		{
			Spellings* box = message->GetInt32("box", 0) == 0 ? fBuiltinSpellings
				: fMineSpellings;
			BString text(box->Field()->Text());
			text << (text.IsEmpty() ? "" : "; ") << message->GetString("spelling", "");
			box->Field()->SetText(text.String());
			_SpellingsEdited(box);
			_ShowSpellings(box, box->Genre());
			break;
		}

		case kLibraryRead:
		{
			fLibrary.clear();
			fLibraryCounts.clear();
			const char* spelling;
			for (int32 i = 0; message->FindString("spelling", i, &spelling) == B_OK; i++) {
				fLibrary.push_back(spelling);
				fLibraryCounts.push_back(message->GetInt32("files", i, 0));
			}
			fLibraryLoaded = true;
			_FillLibraryTab();
			_SpellingsEdited(fBuiltinSpellings);
			_SpellingsEdited(fMineSpellings);
			_ShowSpellings(fBuiltinSpellings, fBuiltinSpellings->Genre());
			_ShowSpellings(fMineSpellings, fMineSpellings->Genre());
			break;
		}

		case kPickedLibraryRow:
			if (fAddFromLibrary != NULL)
				fAddFromLibrary->SetEnabled(fLibraryRows->CurrentSelection() != NULL);
			break;

		case kAddLibraryGenre:
		{
			BRow* row = fLibraryRows != NULL ? fLibraryRows->CurrentSelection() : NULL;
			if (row == NULL)
				break;
			std::string name = ((BStringField*)row->GetField(0))->String();
			if (GenreList::Make(fMine).Canonical(name).empty()) {
				fMine.push_back(name);
				_Save();
				_FillMine();
				fBuiltin->MakeEmpty();
				_FillBuiltin();
				_FillLibraryTab();
			}
			break;
		}

		case kAddGenre:
		{
			if (fMineList->CurrentSelection() >= 0) {
				// the form shows the chosen genre; this clears it for a new one
				fMineList->DeselectAll();
				_ShowSpellings(fMineSpellings, "");
				_UpdateButtons();
				break;
			}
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
			std::vector<std::string> extras;
			for (const std::string& spelling : GenreList::Split(fMineSpellings->Field()->Text())) {
				if (GenreList::Key(spelling) != GenreList::Key(name.String()))
					extras.push_back(spelling);
			}
			if (!extras.empty())
				line += " = " + JoinSpellings(extras);
			fMine.push_back(line);
			_Save();
			fName->SetText("");
			fMineSpellings->SetGenre("", "");
			_FillMine();
			_UpdateButtons();
			break;
		}

		case kRemoveGenre:
		{
			int32 selected = fMineList->CurrentSelection();
			if (selected < 0 || selected >= (int32)fMineLines.size())
				break;
			fMineSpellings->SetGenre("", "");
			fMine.erase(fMine.begin() + fMineLines[selected]);
			_Save();
			_FillMine();
			_UpdateButtons();
			break;
		}

		default:
			BView::MessageReceived(message);
	}
}
