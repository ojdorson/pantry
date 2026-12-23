#include "DuplicatesView.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <Directory.h>
#include <Entry.h>
#include <FindDirectory.h>
#include <LayoutBuilder.h>
#include <Path.h>
#include <StringView.h>
#include <Volume.h>

#include <sys/stat.h>

#include <algorithm>
#include <map>

#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DuplicatesView"


static const uint32 kTrashExtras = 'dpTr';
static const uint32 kPutBackExtras = 'dpPb';


static BString
Size(int64 bytes)
{
	BString text;
	if (bytes >= 1000000000LL)
		text.SetToFormat("%.1f GB", bytes / 1e9);
	else
		text.SetToFormat("%.0f MB", bytes / 1e6);
	return text;
}


DuplicatesView::DuplicatesView(const BMessenger& identify)
	:
	BView("duplicates", B_WILL_DRAW),
	fIdentify(identify)
{
	const float em = be_plain_font->Size();
	fList = new BColumnListView("duplicates", B_NAVIGABLE, B_FANCY_BORDER);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Album"), em * 18, em * 8, em * 60,
		B_TRUNCATE_END), 0);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Artist"), em * 12, em * 6, em * 50,
		B_TRUNCATE_END), 1);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Format"), em * 10, em * 5, em * 30,
		B_TRUNCATE_END), 2);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Size"), em * 6, em * 4, em * 12,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 3);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("What happens"), em * 10, em * 6, em * 30,
		B_TRUNCATE_END), 4);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Folder"), em * 30, em * 10, em * 120,
		B_TRUNCATE_MIDDLE), 5);
	fList->SetSortingEnabled(false);

	fTrash = new BButton("trash", B_TRANSLATE("Move the extras to the Trash" B_UTF8_ELLIPSIS),
		new BMessage(kTrashExtras));
	fPutBack = new BButton("putback", B_TRANSLATE("Put them back"), new BMessage(kPutBackExtras));
	fPutBack->SetEnabled(false);
	fStatus = new BStringView("status", "");
	fStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BStringView("intro", B_TRANSLATE(
			"The same album twice in the same format. The folder with the fullest tags stays.")))
		.Add(fList)
		.AddGroup(B_HORIZONTAL)
			.Add(fTrash)
			.Add(fPutBack)
			.Add(fStatus)
		.End()
	.End();
}


void
DuplicatesView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fTrash->SetTarget(this);
	fPutBack->SetTarget(this);
}


static void
Measure(const Album& album, int64& bytes, int32& completeness)
{
	bytes = 0;
	completeness = 0;
	for (const Track& track : album.tracks) {
		struct stat st;
		if (stat(track.path.String(), &st) == 0)
			bytes += st.st_size;
		for (int i = 0; i < kShownFields; i++)
			completeness += !track.tags.values[i].IsEmpty();
		completeness += track.tags.hasCover ? 1 : 0;
		completeness += track.tags.values[F_MB_RELEASE].IsEmpty() ? 0 : 3;
	}
}


void
DuplicatesView::Show(const std::vector<AlbumPointer>& albums)
{
	fGroups.clear();
	for (const AlbumPointer& album : albums) {
		if (album->copies.empty())
			continue;
		std::vector<const Album*> members(1, album.get());
		for (const AlbumPointer& copy : album->copies)
			members.push_back(copy.get());
		std::map<BString, std::vector<Member>> byFormat;
		for (const Album* member : members) {
			if (member->tracks.empty())
				continue;
			Member entry;
			entry.folder = member->folder;
			entry.format = member->tracks[0].tags.format;
			entry.tracks = member->tracks.size();
			Measure(*member, entry.bytes, entry.completeness);
			byFormat[entry.format].push_back(entry);
		}
		for (auto& pair : byFormat) {
			if (pair.second.size() < 2)
				continue;
			Group group;
			group.name = album->name;
			group.artist = album->artist;
			group.members = pair.second;
			std::stable_sort(group.members.begin(), group.members.end(),
				[](const Member& a, const Member& b) {
					if (a.completeness != b.completeness)
						return a.completeness > b.completeness;
					if (a.bytes != b.bytes)
						return a.bytes > b.bytes;
					return a.folder < b.folder;
				});
			group.members[0].keep = true;
			fGroups.push_back(group);
		}
	}
	std::sort(fGroups.begin(), fGroups.end(), [](const Group& a, const Group& b) {
		return a.artist == b.artist ? a.name < b.name : a.artist < b.artist;
	});
	_Fill();
}


void
DuplicatesView::Focus(const std::vector<BString>& folders)
{
	fFocus.clear();
	fFocus.insert(folders.begin(), folders.end());
}


void
DuplicatesView::_Fill()
{
	fList->Clear();
	int32 extras = 0;
	int64 bytes = 0;
	for (const Group& group : fGroups) {
		bool first = true;
		for (const Member& member : group.members) {
			BRow* row = new BRow();
			row->SetField(new BStringField(first ? group.name : BString()), 0);
			row->SetField(new BStringField(first ? group.artist : BString()), 1);
			row->SetField(new BStringField(member.format), 2);
			row->SetField(new BStringField(Size(member.bytes)), 3);
			row->SetField(new BStringField(member.keep ? B_TRANSLATE("Stays")
				: B_TRANSLATE("Goes to the Trash")), 4);
			row->SetField(new BStringField(member.folder), 5);
			fList->AddRow(row);
			first = false;
			if (!member.keep) {
				extras++;
				bytes += member.bytes;
			}
		}
	}
	fTrash->SetEnabled(extras > 0);
	BString text;
	if (fGroups.empty())
		text = B_TRANSLATE("No album is there twice in the same format.");
	else
		text.SetToFormat(B_TRANSLATE("%d albums have extras: %d folders, %s."),
			(int)fGroups.size(), (int)extras, Size(bytes).String());
	fStatus->SetText(text);
}


void
DuplicatesView::_Trash()
{
	std::vector<Moved> done;
	int32 failed = 0;
	for (const Group& group : fGroups) {
		for (const Member& member : group.members) {
			if (member.keep)
				continue;
			BEntry entry(member.folder.String());
			BPath path;
			entry.GetPath(&path);
			dev_t device = 0;
			struct stat st;
			if (stat(member.folder.String(), &st) == 0)
				device = st.st_dev;
			char buffer[B_PATH_NAME_LENGTH];
			if (find_directory(B_TRASH_DIRECTORY, device, true, buffer, sizeof(buffer)) != B_OK) {
				failed++;
				continue;
			}
			BDirectory trashDirectory(buffer);
			BString name(path.Leaf());
			BString target;
			for (int n = 0; n < 1000; n++) {
				target.SetToFormat("%s/%s", buffer, name.String());
				if (n > 0)
					target.SetToFormat("%s/%s %d", buffer, name.String(), n + 1);
				if (!BEntry(target.String()).Exists())
					break;
			}
			BPath targetPath(target.String());
			if (entry.MoveTo(&trashDirectory, targetPath.Leaf()) != B_OK) {
				failed++;
				continue;
			}
			Moved moved;
			moved.from = member.folder;
			moved.to = target;
			done.push_back(moved);
		}
	}
	fMoved.insert(fMoved.end(), done.begin(), done.end());
	fPutBack->SetEnabled(!fMoved.empty());
	BString text;
	text.SetToFormat(B_TRANSLATE("%d folders are in the Trash."), (int)done.size());
	if (failed > 0) {
		BString tail;
		tail.SetToFormat(B_TRANSLATE(" %d couldn't be moved."), (int)failed);
		text << tail;
	}
	fStatus->SetText(text);
	fGroups.clear();
	fList->Clear();
	fTrash->SetEnabled(false);
	fIdentify.SendMessage(kMsgRescan);
}


void
DuplicatesView::_PutBack()
{
	int32 restored = 0;
	for (auto it = fMoved.rbegin(); it != fMoved.rend(); ++it) {
		BEntry entry(it->to.String());
		BPath original(it->from.String());
		BPath parent;
		original.GetParent(&parent);
		BDirectory directory(parent.Path());
		if (!BEntry(it->from.String()).Exists() && entry.MoveTo(&directory, original.Leaf()) == B_OK)
			restored++;
	}
	fMoved.clear();
	fPutBack->SetEnabled(false);
	BString text;
	text.SetToFormat(B_TRANSLATE("%d folders put back."), (int)restored);
	fStatus->SetText(text);
	fIdentify.SendMessage(kMsgRescan);
}


void
DuplicatesView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kTrashExtras:
		{
			int32 extras = 0;
			int64 bytes = 0;
			for (const Group& group : fGroups) {
				for (const Member& member : group.members) {
					if (!member.keep) {
						extras++;
						bytes += member.bytes;
					}
				}
			}
			BString text;
			text.SetToFormat(B_TRANSLATE("Move %d folders (%s) to the Trash? The folder with the "
				"fullest tags stays in each group. The others can be put back from here, or "
				"from the Trash."), (int)extras, Size(bytes).String());
			BAlert* alert = new BAlert(B_TRANSLATE("Move to the Trash"), text.String(),
				B_TRANSLATE("Cancel"), B_TRANSLATE("Move to the Trash"), NULL, B_WIDTH_AS_USUAL,
				B_WARNING_ALERT);
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() == 1)
				_Trash();
			break;
		}

		case kPutBackExtras:
			_PutBack();
			break;

		default:
			BView::MessageReceived(message);
	}
}
