#ifndef MESSAGES_H
#define MESSAGES_H


#include <SupportDefs.h>


const uint32 kMsgAddFolder = 'adFd';
const uint32 kMsgRescan = 'rscn';
const uint32 kMsgLookUp = 'lkUp';
const uint32 kMsgLibraryChanged = 'lbCh';
const uint32 kMsgAlbumGone = 'alGn';
const uint32 kMsgManageFolders = 'mgFd';
const uint32 kMsgAlbumFound = 'alFd';		// "album" pointer to an AlbumPointer
const uint32 kMsgScanDone = 'scDn';			// "files", "albums" int32; "ms" int64
const uint32 kMsgAlbumSelected = 'alSl';
const uint32 kMsgArtistSelected = 'arSl';
const uint32 kMsgFolderToggled = 'fdTg';
const uint32 kMsgMatchAgain = 'mtAg';
const uint32 kMsgBrowse = 'brws';
const uint32 kMsgUseRelease = 'usRl';		// "id" string
const uint32 kMsgTrackSelected = 'trSl';
const uint32 kMsgMatchFound = 'mtFd';		// "proposal" pointer to a Proposal, "status"
const uint32 kMsgChooseRelease = 'chRl';	// "index" int32
const uint32 kMsgApplyMatch = 'apMt';
const uint32 kMsgToAttributes = 'toAt';
const uint32 kMsgToFiles = 'toFl';
const uint32 kMsgWorkProgress = 'wkPr';		// "done", "total" int32
const uint32 kMsgWorkDone = 'wkDn';			// "folder", "failed" int32, "error"
const uint32 kMsgPreviewMoves = 'pvMv';
const uint32 kMsgDoMoves = 'doMv';
const uint32 kMsgMovesDone = 'mvDn';
const uint32 kMsgPlaylistsFound = 'plFd';	// "moves" and "playlists" pointers
const uint32 kMsgPlaylistsDone = 'plDn';	// "updated", "failed" int32
const uint32 kMsgTodoInvoked = 'tdIv';
const uint32 kMsgShowAlbum = 'shAl';		// "folder"
const uint32 kMsgShowAlbums = 'shAs';	// "folder" (several), "tab", "start"
const uint32 kMsgTodoAct = 'tdAc';
const uint32 kMsgShowInTracker = 'shTr';
const uint32 kMsgReplayGain = 'rpGn';
const uint32 kMsgAddCover = 'adCv';
const uint32 kMsgUndo = 'undo';
const uint32 kMsgShowWelcome = 'shWl';
const uint32 kMsgTabChanged = 'tbCh';
const uint32 kMsgToggleTwins = 'tgTw';
const uint32 kMsgId3Version = 'id3V';		// "version"
const uint32 kMsgSetUpIndexes = 'stIx';
const uint32 kMsgOpenDumbwaiter = 'opDw';
const uint32 kMsgOpenCDMasher = 'opCM';
const uint32 kMsgIndexesDone = 'ixDn';
const uint32 kMsgOpenQuery = 'opQy';		// "name", "predicate"
const uint32 kMsgRemoveFolder = 'rmFd';
const uint32 kMsgShowGenres = 'shGn';
const uint32 kMsgAdvanced = 'adTg';
const uint32 kMsgGenresChanged = 'gnCg';
const uint32 kMsgSetCompilations = 'stCo';	// "name"
const uint32 kMsgShowPreferences = 'shPf';
const uint32 kMsgShowGuide = 'shGd';
const uint32 kMsgOpenDetail = 'opDt';	// "folder": the album's detail window
const uint32 kMsgScopeChanged = 'scCh';		// what the top section selects changed
const uint32 kMsgScopeSettled = 'scSt';


#endif
