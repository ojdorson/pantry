#ifndef ADVANCED_WINDOW_H
#define ADVANCED_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include <memory>
#include <vector>

#include "Combine.h"
#include "Library.h"


class BButton;
class BCheckBox;
class BColumnListView;
class BMenuField;
class BStatusBar;
class BStringView;


// One album, looked up in several places, with every column taken from whichever lookup is
// best for it: the album's details at the top, the tracks below.
class AdvancedWindow : public BWindow {
public:
							AdvancedWindow(const AlbumPointer& album, const BMessenger& identify);

	virtual	void			MessageReceived(BMessage* message);

private:
			void			_LookUp();
			void			_Setup();
			void			_Refresh();
			BMenuField*		_SourceMenu(const char* name, Field field);
			void			_Write();

			AlbumPointer	fAlbum;
			BMessenger		fIdentify;
			GenreList		fGenres;
			Combination		fCombination;
			bool			fReady = false;
			bool			fBusy = false;
			BStringView*	fStatus;
			BStringView*	fSources;
			std::vector<BMenuField*>	fMenus;		// by position in kCombinable
			std::vector<BStringView*>	fAlbumValues;
			BColumnListView*	fTracks;
			BCheckBox*		fReplace;
			BButton*		fWrite;
			BStatusBar*		fProgress;
};


#endif
