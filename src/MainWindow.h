#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include <atomic>


class BFilePanel;
class BMenu;
class BMenuItem;
class BTabView;
class BSplitView;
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
class GenreEditor;
class BMessageRunner;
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
			BTabView*			fAlbumTabs;
			BSplitView*			fAlbumsSplit;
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
			BMessageRunner*		fScopeRunner = NULL;
			bool				fMeasureAfter = false;
			BFilePanel*			fPanel = NULL;
			FolderListWindow*	fFolderWindow = NULL;
			BWindow*			fPreferences = NULL;
			BMessenger			fGuide;
			BMenu*				fFolderMenu;
			std::atomic<bool>	fCancelIndex;
};


#endif
