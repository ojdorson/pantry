#ifndef ALBUM_ART_VIEW_H
#define ALBUM_ART_VIEW_H


#include <Messenger.h>
#include <Node.h>
#include <View.h>

#include <vector>

#include "Cover.h"
#include "Library.h"


class BBitmap;
class BButton;
class BCheckBox;
class BFilePanel;
class BListView;
class IdentifyView;
class BMenuField;
class BPopUpMenu;
class BStatusBar;
class BStringView;


// The picture area: one bitmap, as large as fits, with its proportions kept.
class CoverDisplay : public BView {
public:
							CoverDisplay();
							~CoverDisplay();

	virtual	void			Draw(BRect updateRect);

			void			SetBitmap(BBitmap* bitmap, const char* message);
			void			SetTarget(const BMessenger& target) { fTarget = target; }
	virtual	void			MessageReceived(BMessage* message);
			BBitmap*		Bitmap() const { return fBitmap; }

private:
			BBitmap*		fBitmap = NULL;
			BString			fMessage;
			BMessenger		fTarget;
};


// Finds the pictures a release has on the Cover Art Archive, shows them one by one beside
// the one in the files, and puts the chosen one into every file of the album.
class AlbumArtView : public BView {
public:
							AlbumArtView(IdentifyView* identify);
							~AlbumArtView();

	virtual	void			AttachedToWindow();
	virtual	void			MessageReceived(BMessage* message);

			void			Show(const AlbumPointer& current);

private:
	struct Item {
		BString		label;			// "In your files", "Front", ...
		CoverImage	image;
		bool		embedded = false;
		BString		path;			// the picture as shown, once it is on disk
	};

			void			_Load(const AlbumPointer& album);
			void			_Artists(const AlbumPointer& current);
			void			_Albums(const AlbumPointer& current);
			void			_AddFile(const BString& path, const char* label);
			void			_Sizes();
			void			_Select(int32 index);
			void			_ListSources();
			void			_Watch();
			void			_StopWatching();
			void			_ShowItem();
			void			_Use();

			IdentifyView*	fSource;
			BMessenger		fIdentify;
			std::vector<AlbumPointer>	fAlbums;
			std::vector<BString>	fArtists;
			std::vector<AlbumPointer>	fShown;
			BListView*		fArtistList;
			BListView*		fAlbumList;
			AlbumPointer	fAlbum;
			BString			fRelease;
			std::vector<Item>	fItems;
			int32			fIndex = -1;
			int32			fGeneration = 0;

			BStringView*	fTitle;
			CoverDisplay*	fDisplay;
			BButton*		fPrevious;
			BButton*		fNext;
			BStringView*	fDetails;
			BPopUpMenu*		fSourceMenu;
			BPopUpMenu*		fLosslessMenu;
			BPopUpMenu*		fLossyMenu;
			BCheckBox*		fSaveCover;
			BButton*		fChoose;
			BButton*		fSearch;
			BFilePanel*		fPanel = NULL;
			std::vector<node_ref>	fWatched;
			BButton*		fUse;
			BStringView*	fStatus;
			BStatusBar*		fProgress;
};


#endif
