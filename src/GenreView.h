#ifndef GENRE_VIEW_H
#define GENRE_VIEW_H


#include <Messenger.h>
#include <View.h>

#include <map>
#include <set>
#include <vector>

#include "Genres.h"
#include "Library.h"


class BButton;
class BColumnListView;
class BRow;
class BStatusBar;
class BStringView;


// The spellings of genre found in the library, set against the shared genre list: what a
// value becomes, what is not in the list and needs a look. Changes are written the careful
// way and can be undone from History.
class GenreView : public BView {
public:
							GenreView(const BMessenger& identify);

	virtual	void			AttachedToWindow();
	virtual	void			MessageReceived(BMessage* message);

			void			Show(const std::vector<AlbumPointer>& albums);

private:
	struct Group {
		BString					raw;
		BString					proposed;
		std::vector<BString>	unknown;
		std::vector<BString>	paths;
		std::set<BString>		folders;
	};

			void			_Fill();
			void			_Write(const std::vector<std::pair<BString, BString>>& changes,
								const std::set<BString>& folders);
			void			_ChooseFor(const Group& group);

			BMessenger		fIdentify;
			GenreList		fList;
			std::vector<Group>	fGroups;
			std::map<BRow*, size_t>	fRows;
			bool			fBusy = false;
			BColumnListView*	fListView;
			BButton*		fFix;
			BButton*		fChoose;
			BStringView*	fStatus;
			BStatusBar*		fProgress;
};


#endif
