#include "Settings.h"

#include <File.h>
#include <Message.h>
#include <Path.h>

#include "History.h"


static BString
SettingsPath()
{
	BString folder;
	PantrySettingsFolder(folder);
	BPath path(folder.String());
	path.Append("settings");
	return path.Path();
}


void
LoadSettings(Settings& settings)
{
	BFile file(SettingsPath().String(), B_READ_ONLY);
	BMessage message;
	if (file.InitCheck() != B_OK || message.Unflatten(&file) != B_OK)
		return;
	settings.folders.clear();
	BString folder;
	for (int32 i = 0; message.FindString("folder", i, &folder) == B_OK; i++)
		settings.folders.push_back(folder);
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
}


void
SaveSettings(const Settings& settings)
{
	BMessage message;
	for (const BString& folder : settings.folders)
		message.AddString("folder", folder);
	for (const BString& folder : settings.hidden)
		message.AddString("hidden", folder);
	message.AddInt32("id3", settings.id3Version);
	message.AddBool("twins", settings.twins);
	message.AddInt32("lossless cover", settings.losslessCover);
	message.AddInt32("lossy cover", settings.lossyCover);
	message.AddBool("save cover", settings.saveCover);
	message.AddString("compilations", settings.compilations);
	message.AddBool("welcomed", settings.welcomed);
	BFile file(SettingsPath().String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() == B_OK)
		message.Flatten(&file);
}
