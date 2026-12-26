#include "VerifyView.h"

#include <Button.h>
#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <LayoutBuilder.h>
#include <StatusBar.h>
#include <StringView.h>

#include <thread>

#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "VerifyView"


static const uint32 kVerifyRun = 'vfRn';
static const uint32 kVerifyRecord = 'vfRc';
static const uint32 kVerifyStop = 'vfSt';
static const uint32 kVerifyOne = 'vfOn';
static const uint32 kVerifyProgress = 'vfPr';
static const uint32 kVerifyDone = 'vfDn';


VerifyView::VerifyView()
	:
	BView("verify", B_WILL_DRAW),
	fCancel(false)
{
	const float em = be_plain_font->Size();
	fList = new BColumnListView("verify", B_NAVIGABLE, B_FANCY_BORDER);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Album"), em * 20, em * 8, em * 60,
		B_TRUNCATE_END), 0);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Artist"), em * 14, em * 6, em * 50,
		B_TRUNCATE_END), 1);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Result"), em * 14, em * 6, em * 30,
		B_TRUNCATE_END), 2);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("AccurateRip"), em * 8, em * 8, em * 12,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 3);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("CTDB"), em * 5, em * 4, em * 12,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 4);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Note"), em * 24, em * 8, em * 80,
		B_TRUNCATE_END), 5);
	fList->SetSortingEnabled(false);
	fList->SetInvocationMessage(new BMessage(kMsgOpenDetail));

	fCheck = new BButton("check", B_TRANSLATE("Check the albums"), new BMessage(kVerifyRun));
	fRecord = new BButton("record", B_TRANSLATE("Record the results"),
		new BMessage(kVerifyRecord));
	fRecord->SetEnabled(false);
	fStop = new BButton("stop", B_TRANSLATE("Stop"), new BMessage(kVerifyStop));
	fStop->Hide();
	fStatus = new BStringView("status", "");
	fStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fProgress = new BStatusBar("progress");
	fProgress->Hide();

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BStringView("intro", B_TRANSLATE(
			"Lossless CD rips, checked against AccurateRip and the CUETools Database without the "
			"disc. Only lookups are made; nothing is sent.")))
		.Add(fList)
		.AddGroup(B_HORIZONTAL)
			.Add(fCheck)
			.Add(fRecord)
			.Add(fStop)
			.Add(fStatus)
		.End()
		.Add(fProgress)
	.End();
}


void
VerifyView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fCheck->SetTarget(this);
	fRecord->SetTarget(this);
	fStop->SetTarget(this);
}


void
VerifyView::Show(const std::vector<AlbumPointer>& albums)
{
	if (fBusy)
		return;
	fAlbums = albums;
	int32 candidates = 0;
	for (const AlbumPointer& album : albums) {
		BString why;
		candidates += CanVerify(*album, why);
	}
	if (fEntries.empty()) {
		BString text;
		text.SetToFormat(B_TRANSLATE("%d albums can be checked."), (int)candidates);
		if (candidates == 0 && !albums.empty()) {
			BString why;
			CanVerify(*albums[0], why);
			if (!why.IsEmpty())
				text << " " << why;
		} else if (candidates == 0)
			text << " " << B_TRANSLATE("Choose albums above first.");
		fStatus->SetText(text);
	}
}


void
VerifyView::_SetBusy(bool busy)
{
	fBusy = busy;
	fCheck->SetEnabled(!busy);
	if (busy) {
		fRecord->SetEnabled(false);
		fStop->Show();
		fProgress->Show();
	} else {
		fStop->Hide();
		fProgress->Hide();
	}
}


void
VerifyView::_Run()
{
	std::vector<AlbumPointer> todo;
	for (const AlbumPointer& album : fAlbums) {
		BString why;
		if (CanVerify(*album, why))
			todo.push_back(album);
	}
	if (todo.empty()) {
		fStatus->SetText(B_TRANSLATE("No album here is a lossless CD rip."));
		return;
	}
	fEntries.clear();
	fList->Clear();
	fRowFolders.clear();
	fCancel = false;
	fProgress->SetMaxValue(todo.size());
	fProgress->Reset();
	_SetBusy(true);
	fStatus->SetText(B_TRANSLATE("Checking" B_UTF8_ELLIPSIS));

	BMessenger self(this);
	std::thread([self, todo, this]() {
		int32 done = 0;
		for (const AlbumPointer& album : todo) {
			if (fCancel)
				break;
			std::shared_ptr<Entry> entry(new Entry());
			entry->name = album->name;
			entry->folder = album->folder;
			entry->artist = album->artist;
			entry->result = VerifyAlbum(*album, &fCancel);
			BMessage one(kVerifyOne);
			one.AddPointer("entry", new std::shared_ptr<Entry>(entry));
			self.SendMessage(&one);
			BMessage progress(kVerifyProgress);
			progress.AddInt32("done", ++done);
			self.SendMessage(&progress);
		}
		self.SendMessage(kVerifyDone);
	}).detach();
}


void
VerifyView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kVerifyRun:
			_Run();
			break;

		case kVerifyStop:
			fCancel = true;
			break;

		case kVerifyProgress:
			fProgress->SetTo(message->GetInt32("done", 0));
			break;

		case kVerifyOne:
		{
			std::shared_ptr<Entry>* held = NULL;
			if (message->FindPointer("entry", (void**)&held) != B_OK)
				break;
			std::shared_ptr<Entry> entry = *held;
			delete held;
			fEntries.push_back(entry);
			const VerifyResult& result = entry->result;
			BString state, accurate, ctdb;
			switch (result.state) {
				case VERIFY_ALL:
					state = B_TRANSLATE("Every track matches");
					break;
				case VERIFY_SOME:
					state = B_TRANSLATE("Some tracks match");
					break;
				case VERIFY_NONE:
					state = B_TRANSLATE("No track matches");
					break;
				case VERIFY_UNKNOWN:
					state = B_TRANSLATE("Disc not known");
					break;
				case VERIFY_FAILED:
					state = B_TRANSLATE("Couldn't check");
					break;
				default:
					state = B_TRANSLATE("Not checked");
			}
			if (result.accurateRipKnown)
				accurate.SetToFormat("%d / %d", (int)result.accurateRipMatches,
					(int)result.tracks.size());
			if (result.ctdbKnown)
				ctdb.SetToFormat("%d / %d", (int)result.ctdbMatches, (int)result.tracks.size());
			BRow* row = new BRow();
			row->SetField(new BStringField(entry->name), 0);
			row->SetField(new BStringField(entry->artist), 1);
			row->SetField(new BStringField(state), 2);
			row->SetField(new BStringField(accurate), 3);
			row->SetField(new BStringField(ctdb), 4);
			row->SetField(new BStringField(result.note), 5);
			fList->AddRow(row);
			fRowFolders[row] = entry->folder;
			break;
		}

		case kMsgOpenDetail:
		{
			auto found = fRowFolders.find(fList->CurrentSelection());
			if (found != fRowFolders.end()) {
				BMessage open(kMsgOpenDetail);
				open.AddString("folder", found->second);
				Window()->PostMessage(&open);
			}
			break;
		}

		case kVerifyDone:
		{
			_SetBusy(false);
			int32 all = 0, some = 0, none = 0, unknown = 0;
			for (const std::shared_ptr<Entry>& entry : fEntries) {
				all += entry->result.state == VERIFY_ALL;
				some += entry->result.state == VERIFY_SOME;
				none += entry->result.state == VERIFY_NONE;
				unknown += entry->result.state == VERIFY_UNKNOWN;
			}
			fRecord->SetEnabled(all + some > 0);
			BString text;
			text.SetToFormat(B_TRANSLATE("%d verified, %d partly, %d not matching, %d unknown."),
				(int)all, (int)some, (int)none, (int)unknown);
			fStatus->SetText(text);
			break;
		}

		case kVerifyRecord:
		{
			for (const std::shared_ptr<Entry>& entry : fEntries)
				RecordVerification(entry->result);
			fRecord->SetEnabled(false);
			fStatus->SetText(B_TRANSLATE("Recorded on the files as Rip: attributes."));
			break;
		}

		default:
			BView::MessageReceived(message);
	}
}
