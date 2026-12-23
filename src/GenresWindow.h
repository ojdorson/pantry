#ifndef GENRES_WINDOW_H
#define GENRES_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include "Genres.h"


class BButton;
class BListView;
class BMenuField;
class BOutlineListView;
class BTextControl;


// The shared genre list: the built-in one on the left, the person's own additions on the
// right. The additions are kept in the MediaMise settings, so every app sees them.
class GenresWindow : public BWindow {
public:
							GenresWindow(const BMessenger& changed);

	virtual	void			MessageReceived(BMessage* message);

private:
			void			_FillBuiltin();
			void			_FillMine();
			void			_Save();
			void			_UpdateButtons();

			BMessenger		fChanged;
			std::vector<std::string>	fMine;		// "Parent > Name" or "Name"
			BOutlineListView*	fBuiltin;
			BListView*		fMineList;
			BTextControl*	fName;
			BMenuField*		fParentField;
			BButton*		fAdd;
			BButton*		fRemove;
};


#endif
