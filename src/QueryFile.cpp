#include "QueryFile.h"

#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Messenger.h>
#include <NodeInfo.h>
#include <Path.h>

#include <Volume.h>
#include <VolumeRoster.h>
#include <fs_index.h>



status_t
WriteQueryFile(const BString& name, const BString& predicate, entry_ref& ref)
{
	BPath folder;
	status_t status = find_directory(B_USER_CACHE_DIRECTORY, &folder);
	if (status == B_OK)
		status = folder.Append("Pantry/queries");
	if (status == B_OK)
		status = create_directory(folder.Path(), 0755);
	if (status != B_OK)
		return status;

	BPath path(folder);
	path.Append(name.String());
	BFile file(path.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status = file.InitCheck();
	if (status != B_OK)
		return status;
	BNodeInfo(&file).SetType("application/x-vnd.Be-query");
	// the same attribute Tracker's Find window writes
	ssize_t written = file.WriteAttr("_trk/qrystr", B_STRING_TYPE, 0, predicate.String(),
		predicate.Length() + 1);
	if (written != predicate.Length() + 1)
		return B_ERROR;

	// what Find's "Edit Query" shows: the formula mode, with the predicate as its text
	int32 mode = 'Fbyq';
	file.WriteAttr("_trk/qryinitmode", B_INT32_TYPE, 0, &mode, sizeof(mode));
	BString formula(predicate);
	file.WriteAttrString("_trk/qryinitstr", &formula);
	BString everything("All files and folders");
	file.WriteAttrString("_trk/qryinitmime", &everything);
	return get_ref_for_path(path.Path(), &ref);
}


void
OpenInTracker(const entry_ref& ref)
{
	BMessage open(B_REFS_RECEIVED);
	open.AddRef("refs", &ref);
	BMessenger("application/x-vnd.Be-TRAK").SendMessage(&open);
}


bool
AnyDriveIndexes(const BString& predicate)
{
	BString attribute(predicate);
	int32 end = attribute.FindFirst('=');
	int32 greater = attribute.FindFirst('>');
	if (end < 0 || (greater >= 0 && greater < end))
		end = greater;
	if (end > 0)
		attribute.Truncate(end);

	BVolumeRoster roster;
	BVolume volume;
	while (roster.GetNextVolume(&volume) == B_OK) {
		index_info info;
		if (volume.IsPersistent() && volume.KnowsQuery()
			&& fs_stat_index(volume.Device(), attribute.String(), &info) == 0)
			return true;
	}
	return false;
}
