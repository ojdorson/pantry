#ifndef GAP_VIEW_H
#define GAP_VIEW_H


#include <Messenger.h>
#include <View.h>

#include <atomic>
#include <map>
#include <memory>
#include <vector>

#include "GapFill.h"
#include "Library.h"


class BButton;
class BColumnListView;
class BRow;
class BStatusBar;
class BStringView;
class BTextView;


// Looks up the albums that lack a composer, ISRC, recording ID or genre, shows what the
// lookup can supply, and writes it on request. Values a file already has are left alone.
class GapView : public BView {
public:
							GapView(const BMessenger& identify);
	virtual					~GapView();

	virtual	void			AttachedToWindow();
	virtual	void			MessageReceived(BMessage* message);

			void			Show(const std::vector<AlbumPointer>& albums);

private:
	struct Result {
		BString					folder;
		BString					name;
		BString					artist;
		BString					note;		// why nothing can be filled, or the release used
		int32					confidence = 0;
		GapCounts				counts;
		std::vector<WriteJob>	jobs;
		AlbumPointer			album;
		std::vector<Proposal>	candidates;	// weaker matches the person may choose from
		BRow*					row = NULL;
	};

			void			_Fill();
			void			_LookUp();
			void			_Write();
			void			_ChooseMatch();
			void			_UseMatch(int32 result, int32 candidate);
			void			_SetBusy(bool busy);
			BString			_PreviewOf(const Result& result) const;
			void			_ShowPreview();
			void			_SaveReport();

			BMessenger		fIdentify;
			std::vector<AlbumPointer>	fAlbums;
			std::vector<std::shared_ptr<Result>>	fResults;
			bool			fBusy = false;
			std::atomic<bool>	fCancel;
			BColumnListView*	fList;
			BButton*		fLookUp;
			BButton*		fChoose;
			BButton*		fWrite;
			BButton*		fReport;
			BTextView*		fPreview;
			BButton*		fStop;
			BStringView*	fStatus;
			BStatusBar*		fProgress;
};


#endif
