#ifndef HISTORY_VIEW_H
#define HISTORY_VIEW_H


#include <View.h>

#include <map>
#include <vector>

#include "History.h"


class BButton;
class BColumnListView;
class BRow;
class BStringView;


class HistoryView : public BView {
public:
								HistoryView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				Refresh();

private:
			BColumnListView*	fList;
			BStringView*		fStatus;
			BButton*			fUndo;
			std::vector<HistoryEntry>	fEntries;
			std::map<BRow*, std::vector<size_t>>	fRows;	// a row stands for the files changed together
};


#endif
