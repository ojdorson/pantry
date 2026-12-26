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
class BCardLayout;
class BColumnListView;
class BRow;
class BStatusBar;
class BMenuField;
class BListView;
class BScrollView;
class BSplitView;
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
			// the albums the top section selects, copies included
			std::vector<AlbumPointer>	Scope() const;
			// the albums themselves, one for each, without their copies
			std::vector<AlbumPointer>	Picked() const;
			// the top section: library folders, artists and albums
			void				SelectAlbums(const std::vector<BString>& folders);
			BView*				Selection() const { return fSelection; }
			BSplitView*			SelectionSplit() const { return fSelectionSplit; }
			void				LookUpMatches();
			AlbumPointer		CurrentAlbum() const { return fCurrent; }
			BString				CurrentRelease() const { return ReleaseFor(fCurrent); }
			BString				ReleaseFor(const AlbumPointer& album) const;
			const std::vector<AlbumPointer>& Primaries() const { return fPrimaries; }

private:
			void				_ShowDetail();
			void				_ShowSummary();
			void				_ScopeChanged();
			void				_ApplyBatch();
			bool				_NextBatch();
			void				_ShowTrack();
			void				_UpdateButtons();
			void				_SetBusy(bool busy, const char* status);
			void				_Replace(const BString& folder);
			void				_StartWork(uint32 kind, AlbumPointer album);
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

			BSplitView*			fSelectionSplit = NULL;
			BView*				fSelection;
			BCardLayout*		fCards;
			BColumnListView*	fSummary;
			BStringView*		fSummaryNote;
			std::map<BRow*, BString>	fSummaryRows;
			std::deque<AlbumPointer>	fBatch;
			std::set<BString>	fSelectedFolders;	// the albums picked, by folder
			bigtime_t			fSummaryAt = 0;
			int32				fConfident = 0;		// albums in the scope with a match to apply
			bool				fAllAlbums = true;	// the "All Albums" row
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
			BButton*			fLookUp;
			BButton*			fBrowse;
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
