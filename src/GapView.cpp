#include "GapView.h"

#include <Button.h>
#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <LayoutBuilder.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StatusBar.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextView.h>
#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <Path.h>

#include <thread>

#include "App.h"
#include "Messages.h"
#include "Suite.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "GapView"


static const uint32 kGapLookUp = 'gpLk';
static const uint32 kGapWrite = 'gpWr';
static const uint32 kGapChoose = 'gpCh';
static const uint32 kGapPicked = 'gpPk';
static const uint32 kGapStop = 'gpSt';
static const uint32 kGapSelected = 'gpSl';
static const uint32 kGapReport = 'gpRp';
static const uint32 kGapResult = 'gpRs';
static const uint32 kGapLookedUp = 'gpLd';
static const uint32 kGapProgress = 'gpPr';
static const uint32 kGapWritten = 'gpWd';

// a weaker match than this could put the wrong person's name on a track
static const int32 kMinConfidence = 80;


GapView::GapView(const BMessenger& identify)
	:
	BView("gaps", B_WILL_DRAW),
	fIdentify(identify),
	fCancel(false)
{
	const float em = be_plain_font->Size();
	fList = new BColumnListView("gaps", B_NAVIGABLE, B_FANCY_BORDER);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Album"), em * 20, em * 8, em * 60,
		B_TRUNCATE_END), 0);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Artist"), em * 14, em * 6, em * 50,
		B_TRUNCATE_END), 1);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Composer"), em * 6, em * 4, em * 12,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 2);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("ISRC"), em * 5, em * 4, em * 12,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 3);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Recording"), em * 6, em * 4, em * 12,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 4);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Genre"), em * 5, em * 4, em * 12,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 5);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Note"), em * 24, em * 8, em * 80,
		B_TRUNCATE_END), 6);
	fList->SetSortingEnabled(false);
	fList->SetInvocationMessage(new BMessage(kMsgOpenDetail));
	fList->SetSelectionMessage(new BMessage(kGapSelected));
	fPreview = new BTextView("preview");
	fPreview->MakeEditable(false);
	fPreview->SetWordWrap(false);
	fPreview->SetInsets(6, 4, 6, 4);
	BScrollView* previewScroll = new BScrollView("previewScroll", fPreview, 0, true, true,
		B_FANCY_BORDER);
	previewScroll->SetExplicitMinSize(BSize(B_SIZE_UNSET, be_plain_font->Size() * 7));
	fReport = new BButton("report", B_TRANSLATE("Save a report" B_UTF8_ELLIPSIS),
		new BMessage(kGapReport));
	fReport->SetEnabled(false);

	fLookUp = new BButton("lookup", B_TRANSLATE("Look up the gaps"), new BMessage(kGapLookUp));
	fChoose = new BButton("choose", B_TRANSLATE("Use another match" B_UTF8_ELLIPSIS),
		new BMessage(kGapChoose));
	fChoose->SetEnabled(false);
	fWrite = new BButton("write", B_TRANSLATE("Fill them in"), new BMessage(kGapWrite));
	fWrite->SetEnabled(false);
	fStop = new BButton("stop", B_TRANSLATE("Stop"), new BMessage(kGapStop));
	fStop->Hide();
	fStatus = new BStringView("status", "");
	fStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fProgress = new BStatusBar("progress");
	fProgress->Hide();

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BStringView("intro", B_TRANSLATE(
			"Composers, ISRCs, recording IDs and genres that tracks lack, from the album's "
			"MusicBrainz release.")))
		.Add(fList)
		.Add(previewScroll)
		.AddGroup(B_HORIZONTAL)
			.Add(fLookUp)
			.Add(fChoose)
			.Add(fWrite)
			.Add(fReport)
			.Add(fStop)
			.Add(fStatus)
		.End()
		.Add(fProgress)
	.End();
}


GapView::~GapView()
{
}


void
GapView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fLookUp->SetTarget(this);
	fChoose->SetTarget(this);
	fWrite->SetTarget(this);
	fReport->SetTarget(this);
	fList->SetTarget(this);
	fStop->SetTarget(this);
}


void
GapView::Show(const std::vector<AlbumPointer>& albums)
{
	if (fBusy)
		return;
	fAlbums = albums;
	int32 tracks = 0, albumsWith = 0;
	for (const AlbumPointer& album : albums) {
		int32 count = 0;
		for (const Track& track : album->tracks)
			count += HasGaps(track);
		tracks += count;
		albumsWith += count > 0;
	}
	if (fResults.empty()) {
		BString text;
		text.SetToFormat(B_TRANSLATE("%d tracks on %d albums lack something."), (int)tracks,
			(int)albumsWith);
		fStatus->SetText(text);
	}
}


void
GapView::_SetBusy(bool busy)
{
	fBusy = busy;
	fLookUp->SetEnabled(!busy);
	fWrite->SetEnabled(!busy && !fResults.empty());
	if (busy) {
		fStop->Show();
		fProgress->Show();
	} else {
		fStop->Hide();
		fProgress->Hide();
	}
}


void
GapView::_LookUp()
{
	std::vector<AlbumPointer> todo;
	for (const AlbumPointer& album : fAlbums) {
		for (const Track& track : album->tracks) {
			if (HasGaps(track)) {
				todo.push_back(album);
				break;
			}
		}
	}
	if (todo.empty()) {
		fStatus->SetText(B_TRANSLATE("Nothing is missing."));
		return;
	}
	fResults.clear();
	fList->Clear();
	fCancel = false;
	fProgress->SetMaxValue(todo.size());
	fProgress->Reset();
	_SetBusy(true);
	fStatus->SetText(B_TRANSLATE("Looking up" B_UTF8_ELLIPSIS));

	BMessenger self(this);
	std::vector<std::string> mine = UserGenres();
	std::thread([self, todo, mine, this]() {
		GenreList genres = GenreList::Make(mine);
		int32 done = 0;
		for (const AlbumPointer& album : todo) {
			if (fCancel)
				break;
			std::shared_ptr<Result> result(new Result());
			result->folder = album->folder;
			result->name = album->name;
			result->artist = album->artist;
			std::vector<Proposal> proposals;
			status_t status = FindReleases(*album, proposals);
			if (status != B_OK || proposals.empty()) {
				result->note = status == B_ENTRY_NOT_FOUND
					? B_TRANSLATE("No release found") : B_TRANSLATE("The lookup failed");
			} else if (proposals.front().confidence < kMinConfidence) {
				result->confidence = proposals.front().confidence;
				result->note.SetToFormat(B_TRANSLATE("The best match is only %s: %s"),
					ConfidenceWord(result->confidence), proposals.front().release.title.String());
				result->album = album;
				result->candidates = proposals;
				if (result->candidates.size() > 5)
					result->candidates.resize(5);
			} else {
				const Proposal& best = proposals.front();
				result->confidence = best.confidence;
				FindGaps(*album, best, genres, result->jobs, result->counts);
				result->note.SetToFormat("%s: %s", ConfidenceWord(best.confidence),
					best.release.title.String());
				if (result->counts.skipped > 0) {
					BString extra;
					extra.SetToFormat(B_TRANSLATE(" (%d tracks left alone)"),
						(int)result->counts.skipped);
					result->note << extra;
				}
			}
			BMessage found(kGapResult);
			found.AddPointer("result", new std::shared_ptr<Result>(result));
			self.SendMessage(&found);
			BMessage progress(kGapProgress);
			progress.AddInt32("done", ++done);
			self.SendMessage(&progress);
		}
		self.SendMessage(kGapLookedUp);
	}).detach();
}


void
GapView::_Write()
{
	std::vector<WriteJob> jobs;
	std::vector<BString> folders;
	for (const std::shared_ptr<Result>& result : fResults) {
		if (result->jobs.empty())
			continue;
		jobs.insert(jobs.end(), result->jobs.begin(), result->jobs.end());
		folders.push_back(result->folder);
	}
	if (jobs.empty())
		return;
	fCancel = false;
	fProgress->SetMaxValue(jobs.size());
	fProgress->Reset();
	_SetBusy(true);
	fStatus->SetText(B_TRANSLATE("Writing" B_UTF8_ELLIPSIS));

	WriteOptions options;
	options.twins = gSettings.twins;
	options.id3Version = gSettings.id3Version;
	BMessenger self(this);
	std::thread([self, jobs, folders, options, this]() {
		int32 done = 0, failed = 0;
		BString firstError;
		for (const WriteJob& job : jobs) {
			if (fCancel)
				break;
			BString error;
			if (ApplyJob(job, options, error) != B_OK) {
				failed++;
				if (firstError.IsEmpty())
					firstError = error;
			}
			BMessage progress(kGapProgress);
			progress.AddInt32("done", ++done);
			self.SendMessage(&progress);
		}
		BMessage finished(kGapWritten);
		finished.AddInt32("failed", failed);
		finished.AddInt32("written", done - failed);
		finished.AddString("error", firstError);
		for (const BString& folder : folders)
			finished.AddString("folder", folder);
		self.SendMessage(&finished);
	}).detach();
}


void
GapView::_ChooseMatch()
{
	BRow* selected = fList->CurrentSelection();
	int32 index = -1;
	for (size_t i = 0; i < fResults.size(); i++) {
		if (fResults[i]->row == selected)
			index = i;
	}
	if (index < 0 || fResults[index]->candidates.empty()) {
		fStatus->SetText(B_TRANSLATE("Select an album marked as a weak match first."));
		return;
	}
	const Result& result = *fResults[index];
	BPopUpMenu* menu = new BPopUpMenu("matches", false, false);
	menu->SetAsyncAutoDestruct(true);
	for (size_t i = 0; i < result.candidates.size(); i++) {
		const Proposal& proposal = result.candidates[i];
		const MBRelease& release = proposal.release;
		BString label;
		label.SetToFormat(B_TRANSLATE("%s, %s (%s %s, %d tracks): %s"), release.title.String(),
			release.artist.String(), release.date.String(), release.country.String(),
			(int)release.tracks.size(), ConfidenceWord(proposal.confidence));
		BMessage* picked = new BMessage(kGapPicked);
		picked->AddInt32("result", index);
		picked->AddInt32("candidate", i);
		menu->AddItem(new BMenuItem(label, picked));
	}
	menu->SetTargetForItems(this);
	menu->Go(fChoose->ConvertToScreen(BPoint(0, fChoose->Bounds().Height())), true, true, true);
}


void
GapView::_UseMatch(int32 resultIndex, int32 candidateIndex)
{
	if (resultIndex < 0 || resultIndex >= (int32)fResults.size())
		return;
	Result& result = *fResults[resultIndex];
	if (candidateIndex < 0 || candidateIndex >= (int32)result.candidates.size())
		return;
	Proposal proposal = result.candidates[candidateIndex];
	// the person chose it; each track still has to be the same recording to be filled
	proposal.confidence = 100;
	result.jobs.clear();
	result.counts = GapCounts();
	GenreList genres = GenreList::Make(UserGenres());
	FindGaps(*result.album, proposal, genres, result.jobs, result.counts);
	result.confidence = 100;
	if (result.jobs.empty())
		result.note.SetToFormat(B_TRANSLATE("Nothing to fill in from: %s"),
			proposal.release.title.String());
	else
		result.note.SetToFormat(B_TRANSLATE("Your choice: %s"), proposal.release.title.String());
	if (result.counts.skipped > 0) {
		BString extra;
		extra.SetToFormat(B_TRANSLATE(" (%d tracks left alone)"), (int)result.counts.skipped);
		result.note << extra;
	}
	result.candidates.clear();

	auto count = [](int32 n) {
		BString text;
		if (n > 0)
			text << n;
		return text;
	};
	result.row->SetField(new BStringField(count(result.counts.composer)), 2);
	result.row->SetField(new BStringField(count(result.counts.isrc)), 3);
	result.row->SetField(new BStringField(count(result.counts.recording)), 4);
	result.row->SetField(new BStringField(count(result.counts.genre)), 5);
	result.row->SetField(new BStringField(result.note), 6);
	fList->UpdateRow(result.row);

	int32 jobs = 0, albums = 0;
	bool choices = false;
	for (const std::shared_ptr<Result>& other : fResults) {
		jobs += other->jobs.size();
		albums += !other->jobs.empty();
		choices = choices || !other->candidates.empty();
	}
	fWrite->SetEnabled(jobs > 0);
	fReport->SetEnabled(!fResults.empty());
	fChoose->SetEnabled(choices);
	BString text;
	text.SetToFormat(B_TRANSLATE("%d tracks on %d albums can be filled in."), (int)jobs,
		(int)albums);
	fStatus->SetText(text);
}


void
GapView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgOpenDetail:
		{
			BRow* selected = fList->CurrentSelection();
			for (const auto& result : fResults) {
				if (result->row == selected && result->album.get() != NULL) {
					BMessage open(kMsgOpenDetail);
					open.AddString("folder", result->album->folder);
					Window()->PostMessage(&open);
				}
			}
			break;
		}

		case kGapLookUp:
			_LookUp();
			break;

		case kGapWrite:
			_Write();
			break;

		case kGapStop:
			fCancel = true;
			break;

		case kGapProgress:
			fProgress->SetTo(message->GetInt32("done", 0));
			break;

		case kGapResult:
		{
			std::shared_ptr<Result>* held = NULL;
			if (message->FindPointer("result", (void**)&held) != B_OK)
				break;
			std::shared_ptr<Result> result = *held;
			delete held;
			fResults.push_back(result);
			auto count = [](int32 n) {
				BString text;
				if (n > 0)
					text << n;
				return text;
			};
			BRow* row = new BRow();
			row->SetField(new BStringField(result->name), 0);
			row->SetField(new BStringField(result->artist), 1);
			row->SetField(new BStringField(count(result->counts.composer)), 2);
			row->SetField(new BStringField(count(result->counts.isrc)), 3);
			row->SetField(new BStringField(count(result->counts.recording)), 4);
			row->SetField(new BStringField(count(result->counts.genre)), 5);
			row->SetField(new BStringField(result->note), 6);
			fList->AddRow(row);
			result->row = row;
			break;
		}

		case kGapSelected:
			_ShowPreview();
			break;

		case kGapReport:
			_SaveReport();
			break;

		case kGapChoose:
			_ChooseMatch();
			break;

		case kGapPicked:
			_UseMatch(message->GetInt32("result", -1), message->GetInt32("candidate", -1));
			break;

		case kGapLookedUp:
		{
			_SetBusy(false);
			int32 jobs = 0, albums = 0;
			bool choices = false;
			for (const std::shared_ptr<Result>& result : fResults)
				choices = choices || !result->candidates.empty();
			fChoose->SetEnabled(choices);
			fReport->SetEnabled(!fResults.empty());
			for (const std::shared_ptr<Result>& result : fResults) {
				jobs += result->jobs.size();
				albums += !result->jobs.empty();
			}
			fWrite->SetEnabled(jobs > 0);
			BString text;
			if (fCancel)
				text = B_TRANSLATE("Stopped. ");
			BString tail;
			tail.SetToFormat(B_TRANSLATE("%d tracks on %d albums can be filled in."), (int)jobs,
				(int)albums);
			text << tail;
			fStatus->SetText(text);
			break;
		}

		case kGapWritten:
		{
			int32 failed = message->GetInt32("failed", 0);
			BMessage rescan(kMsgWorkDone);
			rescan.AddBool("keep", true);
			rescan.AddInt32("failed", failed);
			rescan.AddString("error", message->GetString("error", ""));
			BString folder;
			for (int32 i = 0; message->FindString("folder", i, &folder) == B_OK; i++)
				rescan.AddString(i == 0 ? "folder" : "copy", folder);
			fIdentify.SendMessage(&rescan);
			fResults.clear();
			fList->Clear();
			_SetBusy(false);
			fChoose->SetEnabled(false);
			fWrite->SetEnabled(false);
			BString text;
			text.SetToFormat(B_TRANSLATE("%d tracks filled in. They can be undone in History."),
				(int)message->GetInt32("written", 0));
			fStatus->SetText(text);
			break;
		}

		default:
			BView::MessageReceived(message);
	}
}


BString
GapView::_PreviewOf(const Result& result) const
{
	BString text;
	if (result.jobs.empty()) {
		text << (result.note.IsEmpty() ? BString(B_TRANSLATE("Nothing to fill in.")) : result.note)
			<< "\n";
		return text;
	}
	for (const WriteJob& job : result.jobs) {
		BString title = job.path;
		int32 slash = title.FindLast('/');
		if (slash >= 0)
			title.Remove(0, slash + 1);
		if (result.album.get() != NULL) {
			for (const Track& track : result.album->tracks) {
				if (track.path == job.path) {
					BString number;
					number.SetToFormat("%s%s", track.tags.values[F_TRACK].String(),
						track.tags.values[F_TRACK].IsEmpty() ? "" : "  ");
					title = number;
					title << track.tags.values[F_TITLE];
				}
			}
		}
		text << title << ":";
		bool first = true;
		for (int i = 0; i < F_COUNT; i++) {
			if (job.tags[i].IsEmpty() || i == F_MATCH_SOURCE)
				continue;
			text << (first ? " " : "; ") << kFields[i].label << " = " << job.tags[i];
			first = false;
		}
		text << "\n";
	}
	return text;
}


void
GapView::_ShowPreview()
{
	BRow* selected = fList->CurrentSelection();
	for (const std::shared_ptr<Result>& result : fResults) {
		if (result->row == selected) {
			fPreview->SetText(_PreviewOf(*result).String());
			return;
		}
	}
	fPreview->SetText("");
}


void
GapView::_SaveReport()
{
	BPath path;
	if (find_directory(B_DESKTOP_DIRECTORY, &path, true) != B_OK)
		return;
	path.Append("Pantry fill gaps report.txt");
	BFile file(path.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() != B_OK) {
		fStatus->SetText(B_TRANSLATE("The report could not be saved."));
		return;
	}
	BString text(B_TRANSLATE("Pantry: what Fill gaps would write. Nothing here has been written.\n"));
	text << "\n";
	for (const std::shared_ptr<Result>& result : fResults) {
		text << result->name << " - " << result->artist;
		if (!result->note.IsEmpty())
			text << "  [" << result->note << "]";
		text << "\n" << _PreviewOf(*result) << "\n";
	}
	file.Write(text.String(), text.Length());
	BString status;
	status.SetToFormat(B_TRANSLATE("Saved to %s"), path.Path());
	fStatus->SetText(status);
}
