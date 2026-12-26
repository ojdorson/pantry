#ifndef PREFERENCES_WINDOW_H
#define PREFERENCES_WINDOW_H


#include <Messenger.h>
#include <Window.h>


class BButton;
class BCheckBox;
class BListView;
class BMenuField;
class BTextControl;
class BView;


// Pantry's settings in tabs. Changes apply as they are made; the main window does the
// saving of what it owns.
class PreferencesWindow : public BWindow {
public:
								PreferencesWindow(const BMessenger& main);

	virtual	bool				QuitRequested();
	virtual	void				WindowActivated(bool active);
	virtual	void				MessageReceived(BMessage* message);

private:
			BView*				_LibraryPage();
			BView*				_WritingPage();
			BView*				_LookupPage();
			BView*				_GenresPage();
			void				_FillFolders();
			void				_SaveToken();

			BMessenger			fMain;
			BListView*			fFolders;
			BButton*			fRemove;
			BCheckBox*			fTwins;
			BMenuField*			fId3;
			BTextControl*		fCompilations;
			BTextControl*		fToken;
			BCheckBox*			fGenreList;
};


#endif
