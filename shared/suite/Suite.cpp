#include "Suite.h"

#include <errno.h>
#include <stdlib.h>
#include <unistd.h>

#include <algorithm>
#include <fstream>
#include <sys/stat.h>

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Path.h>


static const char* kLibraryFile = "library";


static SuiteSetup sSetup;


void
SuiteConfigure(const SuiteSetup& setup)
{
	sSetup = setup;
}


static bool
Isolated()
{
	const char* suite = getenv("MEDIAMISE_SETTINGS");
	return (suite != NULL && suite[0] != '\0') || !sSetup.privateFolder.empty();
}


std::string
SuiteFolder()
{
	const char* suite = getenv("MEDIAMISE_SETTINGS");
	if (suite != NULL && suite[0] != '\0')
		return suite;
	if (!sSetup.privateFolder.empty())
		return sSetup.privateFolder + "/suite";
	BPath path;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path, true) != B_OK)
		return "/tmp/MediaMise";
	path.Append("MediaMise");
	return path.Path();
}


static bool
IsFolder(const std::string& path)
{
	BEntry entry(path.c_str(), true);
	return entry.InitCheck() == B_OK && entry.IsDirectory();
}


static void
AddFolders(const BMessage& message, std::vector<std::string>& roots)
{
	const char* folder;
	for (int32 i = 0; message.FindString("folder", i, &folder) == B_OK; i++) {
		std::string path = folder;
		if (!path.empty() && IsFolder(path)
			&& std::find(roots.begin(), roots.end(), path) == roots.end())
			roots.push_back(path);
	}
}


static bool
ReadMessage(const std::string& path, BMessage& message)
{
	BFile file(path.c_str(), B_READ_ONLY);
	return file.InitCheck() == B_OK && message.Unflatten(&file) == B_OK;
}


static std::vector<std::string>
ImportRoots()
{
	std::vector<std::string> roots;

	if (sSetup.importOwnFolders) {
		for (const std::string& line : sSetup.importOwnFolders()) {
			if (!line.empty() && IsFolder(line)
				&& std::find(roots.begin(), roots.end(), line) == roots.end())
				roots.push_back(line);
		}
	}

	BPath settings;
	if (roots.empty() && find_directory(B_USER_SETTINGS_DIRECTORY, &settings) == B_OK) {
		settings.Append("CDMasher_settings");
		BMessage cdMasher;
		if (ReadMessage(settings.Path(), cdMasher))
			AddFolders(cdMasher, roots);
	}
	return roots;
}


bool
SaveLibraryRoots(const std::vector<std::string>& roots)
{
	std::string folder = SuiteFolder();
	if (create_directory(folder.c_str(), 0755) != B_OK)
		return false;
	BMessage message;
	for (const std::string& root : roots)
		message.AddString("folder", root.c_str());

	// Built under another name and renamed in, so a reader never sees half a file.
	std::string temp = folder + "/" + kLibraryFile + ".tmp";
	BFile file(temp.c_str(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() != B_OK || message.Flatten(&file) != B_OK)
		return false;
	file.Unset();
	return BEntry(temp.c_str()).Rename((folder + "/" + kLibraryFile).c_str(), true) == B_OK;
}


std::vector<std::string>
LibraryRoots()
{
	std::string path = SuiteFolder() + "/" + kLibraryFile;
	BMessage message;
	std::vector<std::string> roots;
	if (ReadMessage(path, message)) {
		const char* folder;
		for (int32 i = 0; message.FindString("folder", i, &folder) == B_OK; i++)
			roots.push_back(folder);
		return roots;
	}
	if (Isolated() || BEntry(path.c_str()).Exists())
		return roots;

	roots = ImportRoots();
	if (!roots.empty())
		SaveLibraryRoots(roots);
	return roots;
}


static std::string
ReadWhole(const std::string& path)
{
	std::ifstream in(path);
	std::string text, line;
	while (std::getline(in, line))
		text += (text.empty() ? "" : "\n") + line;
	return text;
}


static bool
WriteWhole(const std::string& path, const std::string& text, mode_t mode)
{
	std::string folder = SuiteFolder();
	if (create_directory(folder.c_str(), 0755) != B_OK)
		return false;
	std::string temp = path + ".tmp";
	{
		std::ofstream out(temp, std::ios::trunc);
		out << text << "\n";
		if (!out)
			return false;
	}
	chmod(temp.c_str(), mode);
	return BEntry(temp.c_str()).Rename(path.c_str(), true) == B_OK;
}


std::string
DiscogsToken()
{
	std::string path = SuiteFolder() + "/discogs-token";
	std::string token = ReadWhole(path);
	if (!token.empty() || Isolated() || BEntry(path.c_str()).Exists())
		return token;

	BPath settings;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &settings) != B_OK)
		return token;
	settings.Append("CDMasher_settings");
	BMessage cdMasher;
	if (ReadMessage(settings.Path(), cdMasher)) {
		token = cdMasher.GetString("discogs token", "");
		if (!token.empty())
			SaveDiscogsToken(token);
	}
	return token;
}


bool
SaveDiscogsToken(const std::string& token)
{
	return WriteWhole(SuiteFolder() + "/discogs-token", token, 0600);
}


std::vector<std::string>
UserGenres()
{
	std::vector<std::string> lines;
	std::ifstream in(SuiteFolder() + "/genres");
	std::string line;
	while (std::getline(in, line)) {
		if (!line.empty())
			lines.push_back(line);
	}
	return lines;
}


bool
SaveUserGenres(const std::vector<std::string>& lines)
{
	std::string text;
	for (const std::string& line : lines)
		text += (text.empty() ? "" : "\n") + line;
	return WriteWhole(SuiteFolder() + "/genres", text, 0644);
}


bool
UseGenreList()
{
	return access((SuiteFolder() + "/use-genre-list").c_str(), F_OK) == 0;
}


bool
SaveUseGenreList(bool use)
{
	std::string path = SuiteFolder() + "/use-genre-list";
	if (!use)
		return unlink(path.c_str()) == 0 || errno == ENOENT;
	return WriteWhole(path, "", 0644);
}


static std::string sAgent = "MediaMise";


void
SetSuiteAgent(const std::string& agent)
{
	sAgent = agent;
}


std::string
SuiteAgent()
{
	return sAgent;
}
