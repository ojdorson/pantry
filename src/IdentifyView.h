#ifndef IDENTIFY_VIEW_H
#define IDENTIFY_VIEW_H


#include <View.h>

#include <atomic>
#include <deque>
#include <map>
#include <set>
#include <mutex>
#include <vector>

#include "Library.h"
#include "Matcher.h"


class BButton;
class BColumnListView;
class BRow;
class BStatusBar;
class BMenuField;
class BListView;
class BScrollView;
class BMessageRunner;
class BQuery;
class BPopUpMenu;
class BStringView;
class CheckList;
class FieldPane;


class IdentifyView : public BView {
public:
								IdentifyView();
	virtual						~IdentifyView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				Scan();
			const std::vector<AlbumPointer>& Albums() const { return fAlbums; }
			bool				Busy() const { return fBusy; }
			void				SelectAlbum(const BString& folder);
			void				LookUpMatches();
			AlbumPointer		CurrentAlbum() const { return fCurrent; }
			BString				CurrentRelease() const { return ReleaseFor(fCurrent); }
			BString				ReleaseFor(const AlbumPointer& album) const;
			const std::vector<AlbumPointer>& Primaries() const { return fPrimaries; }

private:
			void				_ShowDetail();
			void				_ShowTrack();
			void				_UpdateButtons();
			void				_SetBusy(bool busy, const char* status);
			void				_Replace(const BString& folder);
			void				_StartWork(uint32 kind);
			void				_QueueMatch(const AlbumPointer& album, bool first = false);
			void				_QueueMatches(bool all = false);
			void				_ShowMatchProgress();
			void				_WatchLibrary();
			void				_RebuildFolders();
			void				_RebuildArtists(bool followCurrent = false);
			void				_RebuildAlbums();
			void				_RefreshMarks();
			bool				_Visible(const Album& album) const;
			bool				_TrackNeedsLook(const Track& track, const Proposal* proposal,
									int32 index) const;
			bool				_NeedsLook(const Album& album) const;
			bool				_Settled(const Album& album) const;
			BString				_MatchState(const Album& album);
			bool				_Look(const AlbumPointer& album);

			CheckList*			fFolderList;
			BScrollView*		fFolderScroll;
			BListView*			fArtistList;
			BListView*			fAlbumList;
			BColumnListView*	fTrackList;
			FieldPane*			fAlbumPane;
			FieldPane*			fTrackPane;
			BStringView*		fMatchLine;
			BStringView*		fStatus;
			BStatusBar*			fProgress;
			BStatusBar*			fMatchBar;
			BButton*			fFoldersButton;
			BButton*			fToAttributes;
			BButton*			fToFiles;
			BButton*			fApply;

			std::vector<AlbumPointer>	fAlbums;		// every folder found
			std::vector<AlbumPointer>	fPrimaries;		// one per album, copies folded in
			std::vector<BString>		fArtists;		// the artist list, after "All Artists"
			std::vector<AlbumPointer>	fShown;			// the album list
			std::map<BRow*, int32>	fTrackRows;
			std::map<BString, bool>	fLook;			// whether an album needs a look, by folder
			AlbumPointer		fCurrent;
			std::map<BString, Proposal>	fProposals;
			std::map<BString, std::vector<Proposal>>	fCandidates;
			std::map<BString, status_t>	fMatchStatus;	// lookups that found nothing or failed
			BPopUpMenu*			fReleaseMenu;
			BMenuField*			fReleaseField;
			std::atomic<bool>	fCancel;
			bool				fBusy = false;
			std::deque<AlbumPointer>	fMatchQueue;
			std::mutex			fMatchLock;
			bool				fMatching = false;
			int32				fMatchTotal = 0;
			int32				fMatchDone = 0;
			int32				fMatchFailed = 0;
			bool				fScanning = false;
			std::vector<BQuery*>	fQueries;
			std::set<BString>	fDirty;		// folders that changed, waiting for things to settle
			BMessageRunner*		fDirtyTimer = NULL;
};


#endif
