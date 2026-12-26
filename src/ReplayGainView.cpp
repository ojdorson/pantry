#include "ReplayGainView.h"

#include <Button.h>
#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <LayoutBuilder.h>
#include <StatusBar.h>
#include <StringView.h>

#include <thread>

#include "App.h"
#include "Messages.h"
#include "ReplayGain.h"
#include "TagIO.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ReplayGainView"


const uint32 kMeasureThis = 'rgTh';
const uint32 kMeasureAll = 'rgAl';
const uint32 kMeasureStop = 'rgSt';
const uint32 kMeasureProgress = 'rgPr';
const uint32 kMeasureDone = 'rgDn';


static bool
Lacks(const Album& album)
{
	for (const Track& track : album.tracks) {
		if (track.readable && !track.tags.hasReplayGain)
			return true;
	}
	return false;
}


ReplayGainView::ReplayGainView(const BMessenger& identify)
	:
	BView("replayGain", B_WILL_DRAW),
	fIdentify(identify),
	fCancel(false)
{
	const float em = be_plain_font->Size();

	fTitle = new BStringView("title", "");
	fTitle->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fList = new BColumnListView("gains", B_NAVIGABLE, B_FANCY_BORDER);
	fList->AddColumn(new BStringColumn("#", em * 3, em * 2, em * 6, B_TRUNCATE_END,
		B_ALIGN_RIGHT), 0);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Title"), em * 20, em * 6, em * 80,
		B_TRUNCATE_END), 1);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Track gain"), em * 9, em * 5, em * 20,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 2);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Track peak"), em * 9, em * 5, em * 20,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 3);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Album gain"), em * 9, em * 5, em * 20,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 4);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Album peak"), em * 9, em * 5, em * 20,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 5);
	fList->SetSortingEnabled(false);

	fThis = new BButton("measureThis", B_TRANSLATE("Measure this album"),
		new BMessage(kMeasureThis));
	fAll = new BButton("measureAll", B_TRANSLATE("Measure the albums without it"),
		new BMessage(kMeasureAll));
	fStop = new BButton("stop", B_TRANSLATE("Stop"), new BMessage(kMeasureStop));
	fStop->Hide();
	fStatus = new BStringView("status", "");
	fStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fProgress = new BStatusBar("progress");
	fProgress->Hide();

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BStringView("intro", B_TRANSLATE("ReplayGain tags let players play every album "
			"at the same loudness. Only tags are written; the sound is never changed.")))
		.Add(fTitle)
		.Add(fList)
		.AddGroup(B_HORIZONTAL)
			.Add(fStatus)
			.Add(fProgress)
		.End()
		.AddGroup(B_HORIZONTAL)
			.Add(fAll)
			.Add(fStop)
			.AddGlue()
			.Add(fThis)
		.End()
	.End();
	fThis->MakeDefault(true);
}


ReplayGainView::~ReplayGainView()
{
	fCancel = true;
}


void
ReplayGainView::MeasureAll()
{
	if (Window() != NULL)
		Window()->PostMessage(kMeasureAll, this);
}


void
ReplayGainView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fThis->SetTarget(this);
	fAll->SetTarget(this);
	fStop->SetTarget(this);
}


void
ReplayGainView::Show(const std::vector<AlbumPointer>& picked,
	const std::vector<AlbumPointer>& albums)
{
	fAlbum = picked.size() == 1 ? picked[0] : AlbumPointer();
	fPicked = picked.size();
	fAlbums = albums;
	_Fill();
}


void
ReplayGainView::_Fill()
{
	fList->Clear();
	BString title;
	if (fAlbum.get() != NULL)
		title = fAlbum->name;
	else if (fPicked > 1)
		title.SetToFormat(B_TRANSLATE("%d albums selected"), (int)fPicked);
	fTitle->SetText(title.String());
	bool have = fAlbum.get() != NULL;
	fThis->SetEnabled(have && !fBusy);
	fAll->SetEnabled(!fBusy);
	if (!have)
		return;
	for (const Track& track : fAlbum->tracks) {
		BRow* row = new BRow();
		row->SetField(new BStringField(track.tags.values[F_TRACK]), 0);
		row->SetField(new BStringField(track.tags.values[F_TITLE]), 1);
		row->SetField(new BStringField(track.tags.trackGain), 2);
		row->SetField(new BStringField(track.tags.trackPeak), 3);
		row->SetField(new BStringField(track.tags.albumGain), 4);
		row->SetField(new BStringField(track.tags.albumPeak), 5);
		fList->AddRow(row);
	}
}


void
ReplayGainView::_Measure(const std::vector<AlbumPointer>& albums)
{
	if (fBusy || albums.empty())
		return;
	std::vector<std::vector<BString>> groups;
	std::vector<BString> folders;
	int32 files = 0;
	for (const AlbumPointer& album : albums) {
		groups.push_back(std::vector<BString>());
		for (const Track& track : album->tracks) {
			if (track.readable) {
				groups.back().push_back(track.path);
				files++;
			}
		}
		folders.push_back(album->folder);
	}
	fBusy = true;
	fCancel = false;
	fProgress->SetMaxValue(files);
	fProgress->Reset();
	fProgress->Show();
	fStop->Show();
	fStatus->SetText(B_TRANSLATE("Measuring loudness" B_UTF8_ELLIPSIS));
	_Fill();

	WriteOptions options;
	options.twins = gSettings.twins;
	options.id3Version = gSettings.id3Version;
	BMessenger self(this);
	std::thread([self, groups, folders, options, this]() {
		int32 done = 0, failed = 0;
		BString firstError;
		for (const std::vector<BString>& paths : groups) {
			if (fCancel)
				break;
			BString error;
			int32 before = done;
			if (AddReplayGain(paths, options, &fCancel, [&]() {
				BMessage progress(kMeasureProgress);
				progress.AddInt32("done", ++done);
				self.SendMessage(&progress);
			}, error) != B_OK && !fCancel) {
				failed += paths.size() - (done - before);
				if (firstError.IsEmpty())
					firstError = error;
			}
		}
		BMessage finished(kMeasureDone);
		finished.AddInt32("failed", failed);
		finished.AddString("error", firstError);
		for (const BString& folder : folders)
			finished.AddString("folder", folder);
		self.SendMessage(&finished);
	}).detach();
}


void
ReplayGainView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMeasureThis:
			if (fAlbum.get() != NULL) {
				std::vector<AlbumPointer> members(1, fAlbum);
				members.insert(members.end(), fAlbum->copies.begin(), fAlbum->copies.end());
				_Measure(members);
			}
			break;

		case kMeasureAll:
		{
			std::vector<AlbumPointer> missing;
			for (const AlbumPointer& album : fAlbums) {
				if (Lacks(*album))
					missing.push_back(album);
			}
			if (missing.empty())
				fStatus->SetText(B_TRANSLATE("Every album already has ReplayGain."));
			else
				_Measure(missing);
			break;
		}

		case kMeasureStop:
			fCancel = true;
			break;

		case kMeasureProgress:
			fProgress->SetTo(message->GetInt32("done", 0));
			break;

		case kMeasureDone:
		{
			fBusy = false;
			fProgress->Hide();
			fStop->Hide();
			int32 failed = message->GetInt32("failed", 0);
			BString status;
			if (fCancel)
				status = B_TRANSLATE("Stopped.");
			else if (failed > 0)
				status.SetToFormat(B_TRANSLATE("%d files couldn't be measured. The first: %s"),
					(int)failed, message->GetString("error", ""));
			else
				status = B_TRANSLATE("Done.");
			fStatus->SetText(status);
			// the albums are read again, so the tab and the To do list see the new tags
			BMessage rescan(kMsgWorkDone);
			rescan.AddBool("keep", true);
			rescan.AddInt32("failed", 0);
			BString folder;
			for (int32 i = 0; message->FindString("folder", i, &folder) == B_OK; i++) {
				if (i == 0)
					rescan.AddString("folder", folder);
				else
					rescan.AddString("copy", folder);
			}
			fIdentify.SendMessage(&rescan);
			if (fAlbum.get() != NULL) {
				for (Track& track : fAlbum->tracks) {
					if (track.readable)
						ReadTags(track.path.String(), track.tags);
				}
			}
			_Fill();
			break;
		}

		default:
			BView::MessageReceived(message);
	}
}
