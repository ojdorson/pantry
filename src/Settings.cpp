#include "Settings.h"

#include <File.h>
#include <Message.h>
#include <Path.h>

#include <stdlib.h>

#include "History.h"
#include "Suite.h"


static BString
SettingsPath()
{
	BString folder;
	PantrySettingsFolder(folder);
	BPath path(folder.String());
	path.Append("settings");
	return path.Path();
}


// The library folders are shared with the other apps of the suite. What Pantry kept before
// there was a shared file is imported once.
static void
EnsureSuite()
{
	static bool done = false;
	if (done)
		return;
	done = true;
	SuiteSetup setup;
#ifdef PANTRY_FAULTS
	if (getenv("PANTRY_SETTINGS") != NULL)
		setup.privateFolder = getenv("PANTRY_SETTINGS");
#endif
	setup.importOwnFolders = []() {
		std::vector<std::string> folders;
		BFile file(SettingsPath().String(), B_READ_ONLY);
		BMessage message;
		if (file.InitCheck() == B_OK && message.Unflatten(&file) == B_OK) {
			const char* folder;
			for (int32 i = 0; message.FindString("folder", i, &folder) == B_OK; i++)
				folders.push_back(folder);
		}
		return folders;
	};
	SuiteConfigure(setup);
	SetSuiteAgent("Pantry/0.1 (Haiku)");
}


void
LoadSettings(Settings& settings)
{
	EnsureSuite();
	settings.folders.clear();
	for (const std::string& folder : LibraryRoots())
		settings.folders.push_back(folder.c_str());
	BFile file(SettingsPath().String(), B_READ_ONLY);
	BMessage message;
	if (file.InitCheck() != B_OK || message.Unflatten(&file) != B_OK)
		return;
	BString folder;
	settings.hidden.clear();
	for (int32 i = 0; message.FindString("hidden", i, &folder) == B_OK; i++)
		settings.hidden.push_back(folder);
	settings.id3Version = message.GetInt32("id3", settings.id3Version);
	settings.twins = message.GetBool("twins", settings.twins);
	settings.losslessCover = message.GetInt32("lossless cover", settings.losslessCover);
	settings.lossyCover = message.GetInt32("lossy cover", settings.lossyCover);
	settings.saveCover = message.GetBool("save cover", settings.saveCover);
	settings.compilations = message.GetString("compilations", settings.compilations);
	settings.welcomed = message.GetBool("welcomed", settings.welcomed);
	settings.backupAsked = message.GetBool("backupAsked", settings.backupAsked);
	message.FindRect("frame", &settings.frame);
	for (int32 i = 0; i < 5; i++)
		message.FindFloat("weight", i, &settings.weights[i]);
}


void
SaveSettings(const Settings& settings)
{
	EnsureSuite();
	std::vector<std::string> roots;
	for (const BString& folder : settings.folders)
		roots.push_back(folder.String());
	SaveLibraryRoots(roots);
	BMessage message;
	for (const BString& folder : settings.hidden)
		message.AddString("hidden", folder);
	message.AddInt32("id3", settings.id3Version);
	message.AddBool("twins", settings.twins);
	message.AddInt32("lossless cover", settings.losslessCover);
	message.AddInt32("lossy cover", settings.lossyCover);
	message.AddBool("save cover", settings.saveCover);
	message.AddString("compilations", settings.compilations);
	message.AddBool("welcomed", settings.welcomed);
	message.AddBool("backupAsked", settings.backupAsked);
	if (settings.frame.IsValid())
		message.AddRect("frame", settings.frame);
	for (int32 i = 0; i < 5; i++)
		message.AddFloat("weight", settings.weights[i]);
	BFile file(SettingsPath().String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() == B_OK)
		message.Flatten(&file);
}
