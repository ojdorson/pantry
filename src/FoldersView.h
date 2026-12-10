#ifndef FOLDERS_VIEW_H
#define FOLDERS_VIEW_H


#include <View.h>

#include <vector>

#include "Library.h"
#include "Organize.h"
#include "Playlist.h"


class BButton;
class BColumnListView;
class BStatusBar;
class BStringView;


class FoldersView : public BView {
public:
								FoldersView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			// Called when the tab is shown, with what the library holds.
			void				Preview(const std::vector<AlbumPointer>& albums);

private:
			BColumnListView*	fList;
			BStringView*		fSummary;
			BStatusBar*			fProgress;
			BButton*			fMove;
			std::vector<Move>	fMoves;
			bool				fBusy = false;
};


#endif
