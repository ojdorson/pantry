#include "BackupPrompt.h"

#include <Alert.h>
#include <Catalog.h>
#include <Entry.h>
#include <Node.h>
#include <OS.h>
#include <Path.h>
#include <Query.h>
#include <String.h>
#include <Volume.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <string>
#include <vector>

#include "Install.h"
#include "OfferApp.h"
#include "Suite.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "BackupPrompt"


static const time_t kInterval = 7 * 24 * 60 * 60;


static std::string
StatePath()
{
	return SuiteFolder() + "/backup-prompt";
}


static void
LoadState(time_t& last, bool& never)
{
	last = 0;
	never = false;
	FILE* file = fopen(StatePath().c_str(), "r");
	if (file == NULL)
		return;
	char line[64];
	while (fgets(line, sizeof(line), file) != NULL) {
		if (sscanf(line, "last=%ld", (long*)&last) == 1)
			continue;
		if (strncmp(line, "never=1", 7) == 0)
			never = true;
	}
	fclose(file);
}


static void
SaveState(time_t last, bool never)
{
	std::string path = StatePath();
	std::string temp = path + ".new";
	FILE* file = fopen(temp.c_str(), "w");
	if (file == NULL)
		return;
	fprintf(file, "last=%ld\nnever=%d\n", (long)last, never ? 1 : 0);
	fclose(file);
	rename(temp.c_str(), path.c_str());
}


static bool
IsAudioName(const char* name)
{
	const char* dot = strrchr(name, '.');
	if (dot == NULL)
		return false;
	static const char* const kExtensions[] = { "mp3", "flac", "m4a", "ogg", "opus", "wav", "aif",
		"aiff", "aac", NULL };
	for (int32 i = 0; kExtensions[i] != NULL; i++) {
		if (strcasecmp(dot + 1, kExtensions[i]) == 0)
			return true;
	}
	return false;
}


// True when an audio file in the library was created after the given time. A file's
// modification time is indexed, so the query is cheap; the creation time then tells added
// files from edited ones.
static bool
HasNewMusic(time_t since)
{
	for (const std::string& root : LibraryRoots()) {
		BEntry rootEntry(root.c_str());
		BVolume volume;
		if (rootEntry.GetVolume(&volume) != B_OK || !volume.KnowsQuery())
			continue;
		BQuery query;
		query.SetVolume(&volume);
		query.PushAttr("last_modified");
		query.PushUInt32((uint32)since);
		query.PushOp(B_GE);
		if (query.Fetch() != B_OK)
			continue;
		std::string prefix = root + "/";
		BEntry entry;
		for (int32 seen = 0; seen < 20000 && query.GetNextEntry(&entry) == B_OK; seen++) {
			BPath path;
			if (entry.GetPath(&path) != B_OK || strncmp(path.Path(), prefix.c_str(),
					prefix.size()) != 0 || path.Leaf()[0] == '.' || !IsAudioName(path.Leaf()))
				continue;
			time_t created;
			if (entry.GetCreationTime(&created) == B_OK && created >= since)
				return true;
		}
	}
	return false;
}


static int32
Run(void* data)
{
	BString* appName = (BString*)data;
	time_t last;
	bool never;
	LoadState(last, never);
	time_t now = time(NULL);
	if (never || (last != 0 && now - last < kInterval) || !HasNewMusic(last)) {
		delete appName;
		return 0;
	}
	SaveState(now, false);
	bool installed = IsAppInstalled(kDumbwaiterApp.signature);

	BString text;
	text.SetToFormat(B_TRANSLATE("A copy of your library on another disk is the only real "
		"safety net for your music. %s changes files and can undo what it does, but it can't "
		"bring back a disk that fails."), appName->String());
	text << "\n\n" << B_TRANSLATE("Dumbwaiter copies your albums to other disks and "
		"computers and keeps track of them.");
	BAlert* alert = new BAlert(B_TRANSLATE("Back up your library"), text.String(),
		B_TRANSLATE("Don't show this again"), B_TRANSLATE("Not now"),
		installed ? B_TRANSLATE("Open Dumbwaiter") : B_TRANSLATE("Install Dumbwaiter"),
		B_WIDTH_AS_USUAL, B_INFO_ALERT);
	alert->SetShortcut(1, B_ESCAPE);
	int32 choice = alert->Go();
	delete appName;
	if (choice == 0)
		SaveState(time(NULL), true);
	else if (choice == 2)
		OpenOrInstallApp(kDumbwaiterApp);
	return 0;
}


void
OfferBackup(const char* appName)
{
	thread_id thread = spawn_thread(Run, "backup prompt", B_NORMAL_PRIORITY,
		new BString(appName));
	if (thread >= 0)
		resume_thread(thread);
}
