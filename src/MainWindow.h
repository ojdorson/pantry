#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include <atomic>


class BFilePanel;
class BMenu;
class BMenuItem;
class BTabView;
class AlbumArtView;
class FolderListWindow;
class ReplayGainView;
class FoldersView;
class HistoryView;
class TodoView;
class GenreView;
class GapView;
class DuplicatesView;
class VerifyView;
class GenresWindow;
class IdentifyView;


class MainWindow : public BWindow {
public:
								MainWindow();
	virtual						~MainWindow();

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

private:
			void				_BuildMenus(BMenu* bar);
			void				_AddFolder(const BMessage* message);
			void				_ShowTab();
			void				_SetUpIndexes();

			BTabView*			fTabs;
			IdentifyView*		fIdentify;
			AlbumArtView*		fArt;
			ReplayGainView*		fGain;
			FoldersView*		fFolders;
			HistoryView*		fHistory;
			TodoView*			fTodo;
			GenreView*			fGenres;
			GapView*			fGaps;
			DuplicatesView*		fDupes;
			VerifyView*			fVerify;
			BMessenger			fGenresWindow;
			BFilePanel*			fPanel = NULL;
			FolderListWindow*	fFolderWindow = NULL;
			BMenuItem*			fTwinsItem;
			BMenu*				fId3Menu;
			BMenu*				fFolderMenu;
			std::atomic<bool>	fCancelIndex;
};


#endif
