#ifndef GENRE_EDITOR_H
#define GENRE_EDITOR_H


#include <Messenger.h>
#include <View.h>

#include <map>
#include <string>
#include <vector>


class BButton;
class BColumnListView;
class BListView;
class BMessageRunner;
class BMenuField;
class BOutlineListView;
class BTabView;
class BTextControl;


// The shared genre list: a tab for the built-in genres and one for the person's own. Either
// kind can be given other spellings that become it. The additions are kept in the MediaMise
// settings, so every app sees them. Sends "changed" to the target when they change.
class GenreEditor : public BView {
public:
							GenreEditor(const BMessenger& target, uint32 changed, bool libraryTab = true);

	virtual	void			AttachedToWindow();
	virtual	void			DetachedFromWindow();

			// another tab after the two of the editor, for an app's own
			void			AddTab(BView* view);
	virtual	void			MessageReceived(BMessage* message);

private:
	class Spellings;

			void			_FillBuiltin();
			void			_FillMine();
			void			_Save();
			void			_UpdateButtons();
			void			_IndexMine();
			void			_FillLibraryTab();
			void			_ShowSpellings(Spellings* box, const std::string& name);
			void			_SpellingsEdited(Spellings* box, bool refresh = true);
			int32			_LineFor(const std::string& name) const;
			std::string		_MineName(int32 index) const;

			BMessenger		fTarget;
			uint32			fChanged;
			std::vector<std::string>	fMine;		// "Parent > Name = spellings" or "Name"
			std::vector<int32>	fMineLines;			// the line of each item in the custom list
			BOutlineListView*	fBuiltin;
			BListView*		fMineList;
			BTextControl*	fName;
			BMenuField*		fParentField;
			BButton*		fAdd;
			BButton*		fRemove;
			Spellings*		fBuiltinSpellings;
			Spellings*		fMineSpellings;
			std::vector<std::string>	fLibrary;	// spellings in the person's files
			bool			fLibraryLoaded;
			BMessageRunner*	fTyping;
			BTabView*		fTabs;
			std::vector<int32>	fLibraryCounts;
			BColumnListView*	fLibraryRows;
			BButton*		fAddFromLibrary;
};


#endif
