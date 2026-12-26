#ifndef VERIFY_VIEW_H
#define VERIFY_VIEW_H


#include <View.h>

#include <atomic>
#include <memory>
#include <map>
#include <vector>

#include "Library.h"
#include "Reverify.h"


class BButton;
class BColumnListView;
class BRow;
class BStatusBar;
class BStringView;


// Checks the lossless albums against AccurateRip and the CUETools Database, with no disc.
class VerifyView : public BView {
public:
							VerifyView();

	virtual	void			AttachedToWindow();
	virtual	void			MessageReceived(BMessage* message);

			void			Show(const std::vector<AlbumPointer>& albums);

private:
	struct Entry {
		BString			name;
		BString			artist;
		BString			folder;
		VerifyResult	result;
	};

			void			_Run();
			void			_SetBusy(bool busy);

			std::vector<AlbumPointer>	fAlbums;
			std::vector<std::shared_ptr<Entry>>	fEntries;
			std::map<BRow*, BString>	fRowFolders;
			bool			fBusy = false;
			std::atomic<bool>	fCancel;
			BColumnListView*	fList;
			BButton*		fCheck;
			BButton*		fRecord;
			BButton*		fStop;
			BStringView*	fStatus;
			BStatusBar*		fProgress;
};


#endif
