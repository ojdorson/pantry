#ifndef FOLDER_LIST_WINDOW_H
#define FOLDER_LIST_WINDOW_H


#include <Messenger.h>
#include <Window.h>


class BButton;
class BListView;


// The folders that make up the library, with buttons to add and remove them. Changes apply
// at once.
class FolderListWindow : public BWindow {
public:
								FolderListWindow(const BMessenger& main);

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

			void				Refresh();

private:
			BMessenger			fMain;
			BListView*			fList;
			BButton*			fRemove;
};


#endif
