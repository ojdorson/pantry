#ifndef REPLAY_GAIN_VIEW_H
#define REPLAY_GAIN_VIEW_H


#include <Messenger.h>
#include <View.h>

#include <atomic>
#include <vector>

#include "Library.h"


class BButton;
class BColumnListView;
class BStatusBar;
class BStringView;


// Shows the loudness tags of the selected album and measures albums that have none, so a
// player can level them. The sound itself is never changed.
class ReplayGainView : public BView {
public:
							ReplayGainView(const BMessenger& identify);
	virtual					~ReplayGainView();

	virtual	void			AttachedToWindow();

			// as pressing the button that measures every shown album without it
			void			MeasureAll();
	virtual	void			MessageReceived(BMessage* message);

			// albums is every folder found, for the button that does them all
			void			Show(const std::vector<AlbumPointer>& picked,
								const std::vector<AlbumPointer>& albums);

private:
			void			_Fill();
			void			_Measure(const std::vector<AlbumPointer>& albums);

			BMessenger		fIdentify;
			size_t			fPicked = 0;
			AlbumPointer	fAlbum;
			std::vector<AlbumPointer>	fAlbums;
			bool			fBusy = false;
			std::atomic<bool>	fCancel;

			BStringView*	fTitle;
			BColumnListView*	fList;
			BButton*		fThis;
			BButton*		fAll;
			BButton*		fStop;
			BStringView*	fStatus;
			BStatusBar*		fProgress;
};


#endif
