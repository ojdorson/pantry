#include "HistoryView.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <DateTimeFormat.h>
#include <LayoutBuilder.h>
#include <Path.h>

#include <string.h>
#include <StringView.h>

#include "App.h"
#include "Messages.h"
#include "Writer.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "HistoryView"


HistoryView::HistoryView()
	:
	BView("history", B_WILL_DRAW)
{
	const float em = be_plain_font->Size();
	fList = new BColumnListView("history", B_NAVIGABLE, B_FANCY_BORDER);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("When"), em * 12, em * 6, em * 30,
		B_TRUNCATE_END), 0);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("File"), em * 22, em * 8, em * 100,
		B_TRUNCATE_MIDDLE), 1);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Change"), em * 18, em * 8, em * 60,
		B_TRUNCATE_END), 2);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Status"), em * 7, em * 4, em * 20, B_TRUNCATE_END), 3);
	fList->SetSortingEnabled(false);
	fList->SetSelectionMessage(new BMessage('hsSl'));

	fStatus = new BStringView("status", "");
	fStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fUndo = new BButton("undo", B_TRANSLATE("Undo"), new BMessage(kMsgUndo));
	fUndo->SetEnabled(false);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(fList)
		.AddGroup(B_HORIZONTAL)
			.Add(fStatus)
			.AddGlue()
			.Add(fUndo)
		.End()
	.End();
}


void
HistoryView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fList->SetTarget(this);
	fUndo->SetTarget(this);
}


void
HistoryView::Refresh()
{
	fList->Clear();
	fRows.clear();
	ListHistory(fEntries);

	// changes made together to the files of one folder are one row
	BDateTimeFormat format;
	std::vector<std::vector<size_t>> groups;
	for (size_t i = 0; i < fEntries.size(); i++) {
		const HistoryEntry& entry = fEntries[i];
		BPath folder(entry.path.String());
		folder.GetParent(&folder);
		bool joined = false;
		for (std::vector<size_t>& group : groups) {
			const HistoryEntry& first = fEntries[group.front()];
			BPath other(first.path.String());
			other.GetParent(&other);
			if (first.kind == entry.kind && first.summary == entry.summary
				&& first.undone == entry.undone && other == folder
				&& first.time - entry.time <= 120 && first.time >= entry.time) {
				group.push_back(i);
				joined = true;
				break;
			}
		}
		if (!joined)
			groups.push_back({ i });
	}

	for (const std::vector<size_t>& group : groups) {
		const HistoryEntry& entry = fEntries[group.front()];
		BString when;
		format.Format(when, entry.time, B_MEDIUM_DATE_FORMAT, B_SHORT_TIME_FORMAT);
		// "Artist - Album" from the folders the file is in; the file's own name when alone
		BPath folder(entry.path.String());
		folder.GetParent(&folder);
		BString album(folder.Leaf());
		BPath parent;
		BString where;
		if (folder.GetParent(&parent) == B_OK && strcmp(parent.Path(), "/") != 0)
			where << parent.Leaf() << " - ";
		where << album;
		if (group.size() > 1)
			where.SetToFormat(B_TRANSLATE("%s (%d files)"), where.String(), (int)group.size());
		else {
			BPath file(entry.path.String());
			where << " / " << file.Leaf();
		}
		BRow* row = new BRow();
		row->SetField(new BStringField(when), 0);
		row->SetField(new BStringField(where), 1);
		row->SetField(new BStringField(entry.summary), 2);
		row->SetField(new BStringField(entry.undone ? B_TRANSLATE("Undone") : ""), 3);
		fList->AddRow(row);
		fRows[row] = group;
	}
	BString text;
	text.SetToFormat(B_TRANSLATE("%d changes in the last %d days"), (int)fEntries.size(),
		kKeepDays);
	fStatus->SetText(text);
	fUndo->SetEnabled(false);
}


void
HistoryView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case 'hsSl':
		{
			auto found = fRows.find(fList->CurrentSelection());
			fUndo->SetEnabled(found != fRows.end() && !fEntries[found->second.front()].undone);
			break;
		}

		case kMsgUndo:
		{
			auto found = fRows.find(fList->CurrentSelection());
			if (found == fRows.end())
				break;
			WriteOptions options;
			options.twins = gSettings.twins;
			options.id3Version = gSettings.id3Version;
			BString error;
			int32 failed = 0;
			for (size_t index : found->second) {
				BString oneError;
				if (UndoEntry(fEntries[index], options, oneError) != B_OK) {
					failed++;
					if (error.IsEmpty())
						error = oneError;
				}
			}
			if (failed > 0) {
				BString text;
				text.SetToFormat(B_TRANSLATE("%d couldn't be undone: %s"), (int)failed,
					error.String());
				(new BAlert(B_TRANSLATE("Couldn't undo"), text.String(), B_TRANSLATE("OK"),
					NULL, NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT))->Go(NULL);
			}
			Refresh();
			break;
		}

		default:
			BView::MessageReceived(message);
	}
}
