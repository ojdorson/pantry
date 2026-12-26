#ifndef TODO_VIEW_H
#define TODO_VIEW_H


#include <View.h>

#include <map>
#include <vector>

#include "Library.h"


class BColumnListView;
class BRow;
class BStringView;


// What the library still needs, found by looking at the albums already read.
class TodoView : public BView {
public:
								TodoView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				Show(const std::vector<AlbumPointer>& albums);

private:
			BColumnListView*	fList;
			BView*				fActions;
			BStringView*		fSummary;
			std::map<int32, std::vector<BString>>	fKindFolders;	// by kind: the albums that need it
			std::map<BRow*, std::pair<BString, int32>>	fRows;	// the album's folder, and the tool that fixes it
};


#endif
