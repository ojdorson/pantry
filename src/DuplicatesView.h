#ifndef DUPLICATES_VIEW_H
#define DUPLICATES_VIEW_H


#include <Messenger.h>
#include <View.h>

#include <set>
#include <vector>

#include "Library.h"


class BButton;
class BColumnListView;
class BRow;
class BStringView;


// The same album twice in the same format. Different formats are copies on purpose and are
// never listed. The best-kept folder of each group stays; the others go to the Trash, where
// they can be put back.
class DuplicatesView : public BView {
public:
							DuplicatesView(const BMessenger& identify);

	virtual	void			AttachedToWindow();
	virtual	void			MessageReceived(BMessage* message);

			void			Show(const std::vector<AlbumPointer>& albums);
			// folders the person was sent here to look at (from Dumbwaiter)
			void			Focus(const std::vector<BString>& folders);

private:
	struct Member {
		BString		folder;
		BString		format;
		int64		bytes = 0;
		int32		tracks = 0;
		int32		completeness = 0;
		bool		keep = false;
	};
	struct Group {
		BString				name;
		BString				artist;
		std::vector<Member>	members;
	};
	struct Moved {
		BString	from;
		BString	to;
	};

			void			_Fill();
			void			_Trash();
			void			_PutBack();

			BMessenger		fIdentify;
			std::vector<Group>	fGroups;
			std::set<BString>	fFocus;
			std::vector<Moved>	fMoved;
			BColumnListView*	fList;
			BButton*		fTrash;
			BButton*		fPutBack;
			BStringView*	fStatus;
};


#endif
