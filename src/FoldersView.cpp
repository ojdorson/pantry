#include "FoldersView.h"

#include <Button.h>
#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <Directory.h>
#include <Entry.h>
#include <LayoutBuilder.h>
#include <Path.h>
#include <StatusBar.h>
#include <StringView.h>

#include <unistd.h>

#include <Alert.h>

#include <map>
#include <thread>

#include "App.h"
#include "BackupPrompt.h"
#include "Layout.h"
#include "Messages.h"
#include "Writer.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "FoldersView"


FoldersView::FoldersView()
	:
	BView("folders", B_WILL_DRAW)
{
	const float em = be_plain_font->Size();
	fList = new BColumnListView("moves", B_NAVIGABLE, B_FANCY_BORDER);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Now"), em * 25, em * 8, em * 100,
		B_TRUNCATE_MIDDLE), 0);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Moves to"), em * 25, em * 8, em * 100,
		B_TRUNCATE_MIDDLE), 1);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Note"), em * 8, em * 4, em * 30, B_TRUNCATE_END), 2);
	fList->SetSortingEnabled(false);

	fSummary = new BStringView("summary", "");
	fSummary->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fProgress = new BStatusBar("progress");
	fProgress->Hide();
	fMove = new BButton("move", B_TRANSLATE("Move files"), new BMessage(kMsgDoMoves));
	fMove->MakeDefault(true);
	fMove->SetEnabled(false);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BStringView("intro", B_TRANSLATE(
			"Files below are not where their tags say they belong. Nothing moves until you "
			"press Move files.")))
		.Add(fList)
		.AddGroup(B_HORIZONTAL)
			.Add(fSummary)
			.Add(fProgress)
		.End()
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(fMove)
		.End()
	.End();
}


void
FoldersView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fMove->SetTarget(this);
}


void
FoldersView::Preview(const std::vector<AlbumPointer>& albums)
{
	if (fBusy)
		return;
	fList->Clear();
	fMoves.clear();
	if (gSettings.folders.empty()) {
		fSummary->SetText(B_TRANSLATE("Choose a music folder first."));
		fMove->SetEnabled(false);
		return;
	}
	int32 conflicts = 0;
	for (const AlbumPointer& album : albums) {
		// Artist/Album is kept where it already is: the place that holds the artist folders
		// is two levels above the album, but never above the music folder itself
		BString root;
		for (const BString& folder : gSettings.folders) {
			if (album->folder.StartsWith(folder) && album->folder.Length() > folder.Length())
				root = folder;
		}
		if (root.IsEmpty() || album->artist.IsEmpty())
			continue;
		root = AlbumRoot(*album, root);
		PlanMoves(*album, root, gSettings.compilations, fMoves);
	}
	// paths are shown from the library folder they are in
	auto shown = [](const BString& path) {
		for (const BString& folder : gSettings.folders) {
			if (path.StartsWith(folder) && path.Length() > folder.Length() + 1) {
				BString relative;
				path.CopyInto(relative, folder.Length() + 1, path.Length());
				return relative;
			}
		}
		return path;
	};
	for (const Move& move : fMoves) {
		BRow* row = new BRow();
		row->SetField(new BStringField(shown(move.from)), 0);
		row->SetField(new BStringField(shown(move.to)), 1);
		row->SetField(new BStringField(move.conflict ? B_TRANSLATE("Already there") : ""), 2);
		fList->AddRow(row);
		conflicts += move.conflict;
	}

	BString text;
	if (fMoves.empty())
		text = B_TRANSLATE("Every file is where its tags say it belongs.");
	else {
		text.SetToFormat(B_TRANSLATE("%d files would move."), (int)fMoves.size());
		if (conflicts > 0) {
			BString skipped;
			skipped.SetToFormat(B_TRANSLATE(" %d will be left because something is in the way."),
				(int)conflicts);
			text << skipped;
		}
	}
	fSummary->SetText(text);
	fMove->SetEnabled(fMoves.size() > (size_t)conflicts);
}


void
FoldersView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgDoMoves:
		{
			if (fBusy)
				break;
			OfferBackup("Pantry");
			fBusy = true;
			fMove->SetEnabled(false);
			std::vector<Move> moves;
			for (const Move& move : fMoves) {
				if (!move.conflict)
					moves.push_back(move);
			}
			fProgress->SetMaxValue(moves.size());
			fProgress->Reset();
			fProgress->Show();
			BMessenger self(this);
			std::vector<BString> libraries = gSettings.folders;
			std::thread([moves, self, libraries]() {
				int32 done = 0, failed = 0;
				MoveMap* moved = new MoveMap;

				// a Tracker window arranged for the old folder is wanted for the new one; the
				// old folder may be gone once it is emptied, so its layout is read first
				std::map<BString, BMessage> layouts;
				for (const Move& move : moves) {
					BPath folder(move.from.String());
					folder.GetParent(&folder);
					BString key(folder.Path());
					BMessage layout;
					if (layouts.count(key) == 0 && ReadLayout(key.String(), layout) == B_OK)
						layouts[key] = layout;
				}
				for (const Move& move : moves) {
					BString error;
					if (MoveFile(move.from, move.to, error) != B_OK)
						failed++;
					else
						(*moved)[move.from] = move.to;
					BMessage progress(kMsgWorkProgress);
					progress.AddInt32("done", ++done);
					self.SendMessage(&progress);
				}
				for (const Move& move : moves) {
					if (moved->count(move.from) == 0)
						continue;
					BPath from(move.from.String()), to(move.to.String());
					from.GetParent(&from);
					to.GetParent(&to);
					auto layout = layouts.find(BString(from.Path()));
					if (layout != layouts.end() && !HasLayout(to.Path()))
						ApplyLayout(to.Path(), layout->second);
				}

				// folders emptied by the moves are removed; rmdir leaves any that aren't
				for (const Move& move : moves) {
					BPath parent(move.from.String());
					while (parent.GetParent(&parent) == B_OK && parent.Path()[1] != '\0'
						&& rmdir(parent.Path()) == 0)
						;
				}
				BMessage finished(kMsgMovesDone);
				finished.AddInt32("failed", failed);
				self.SendMessage(&finished);

				// playlists that list a moved file are offered an update
				std::vector<BString> playlists, affected;
				FindPlaylists(libraries, playlists);
				AffectedPlaylists(playlists, *moved, affected);
				if (affected.empty()) {
					delete moved;
					return;
				}
				BMessage found(kMsgPlaylistsFound);
				found.AddPointer("moves", moved);
				found.AddPointer("playlists", new std::vector<BString>(affected));
				self.SendMessage(&found);
			}).detach();
			break;
		}

		case kMsgWorkProgress:
			fProgress->SetTo(message->GetInt32("done", 0));
			break;

		case kMsgMovesDone:
		{
			fBusy = false;
			fProgress->Hide();
			BString text;
			int32 failed = message->GetInt32("failed", 0);
			text = failed == 0 ? B_TRANSLATE("Moved.")
				: B_TRANSLATE("Some files couldn't be moved.");
			fSummary->SetText(text);
			fList->Clear();
			fMoves.clear();
			Window()->PostMessage(kMsgRescan);
			break;
		}

		case kMsgPlaylistsFound:
		{
			MoveMap* moved;
			std::vector<BString>* playlists;
			if (message->FindPointer("moves", (void**)&moved) != B_OK
				|| message->FindPointer("playlists", (void**)&playlists) != B_OK)
				break;
			BString text;
			text.SetToFormat(B_TRANSLATE("%d playlists list files that were just moved. Update "
				"them so they still play? The old versions are kept in History."),
				(int)playlists->size());
			BAlert* alert = new BAlert(B_TRANSLATE("Playlists"), text.String(),
				B_TRANSLATE("Not now"), B_TRANSLATE("Update playlists"), NULL, B_WIDTH_AS_USUAL,
				B_INFO_ALERT);
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() == 0) {
				delete moved;
				delete playlists;
				break;
			}
			BMessenger self(this);
			std::thread([moved, playlists, self]() {
				int32 updated = 0, failed = 0;
				for (const BString& playlist : *playlists) {
					int32 entries;
					BString error;
					if (UpdatePlaylist(playlist, *moved, entries, error) == B_OK)
						updated++;
					else
						failed++;
				}
				BMessage done(kMsgPlaylistsDone);
				done.AddInt32("updated", updated);
				done.AddInt32("failed", failed);
				self.SendMessage(&done);
				delete moved;
				delete playlists;
			}).detach();
			break;
		}

		case kMsgPlaylistsDone:
		{
			BString text;
			text.SetToFormat(B_TRANSLATE("%d playlists updated."),
				(int)message->GetInt32("updated", 0));
			if (message->GetInt32("failed", 0) > 0)
				text << " " << B_TRANSLATE("Some couldn't be.");
			fSummary->SetText(text);
			break;
		}

		default:
			BView::MessageReceived(message);
	}
}
