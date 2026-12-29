#include "Install.h"

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Roster.h>

#include <private/shared/Json.h>

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "Process.h"
#include "Suite.h"


static status_t
Curl(const std::vector<BString>& extra, BString* body)
{
	std::vector<BString> arguments = { "curl", "--silent", "--fail", "--location", "--max-time",
		"600", "--user-agent", SuiteAgent().c_str() };
	arguments.insert(arguments.end(), extra.begin(), extra.end());
	return RunProcess(arguments, [&](const void* data, size_t size) {
		if (body != NULL)
			body->Append((const char*)data, size);
	}, NULL, NULL);
}


status_t
FindLatestPackage(const char* repository, PackageAsset& asset)
{
	BString url("https://api.github.com/repos/");
	url << repository << "/releases/latest";
	BString body;
	status_t status = Curl({ "--header", "Accept: application/vnd.github+json", url }, &body);
	if (status != B_OK)
		return status == B_ERROR ? B_ENTRY_NOT_FOUND : status;
	BMessage release;
	if (BPrivate::BJson::Parse(body, release) != B_OK)
		return B_BAD_DATA;
	BMessage assets;
	if (release.FindMessage("assets", &assets) != B_OK)
		return B_ENTRY_NOT_FOUND;
	for (int32 i = 0;; i++) {
		BString key;
		key << i;
		BMessage item;
		if (assets.FindMessage(key.String(), &item) != B_OK)
			break;
		BString name = item.GetString("name", "");
		if (name.EndsWith("-x86_64.hpkg") && !name.StartsWith("source")) {
			asset.tag = release.GetString("tag_name", "");
			asset.name = name;
			asset.url = item.GetString("browser_download_url", "");
			double size = 0;
			item.FindDouble("size", &size);
			asset.size = (int64)size;
			return asset.url.IsEmpty() ? B_BAD_DATA : B_OK;
		}
	}
	return B_ENTRY_NOT_FOUND;
}


status_t
DownloadPackage(const PackageAsset& asset, BPath& file)
{
	BPath temporary;
	status_t status = find_directory(B_SYSTEM_TEMP_DIRECTORY, &temporary);
	if (status != B_OK)
		return status;
	file = temporary;
	// a name from the web is never trusted as a path
	BString leaf(asset.name);
	leaf.ReplaceAll("/", "_");
	if ((status = file.Append(leaf.String())) != B_OK)
		return status;
	status = Curl({ "--output", file.Path(), asset.url }, NULL);
	if (status != B_OK) {
		unlink(file.Path());
		return status;
	}
	return B_OK;
}


status_t
InstallPackage(const BPath& file, const char* package)
{
	BPath packages;
	status_t status = find_directory(B_USER_PACKAGES_DIRECTORY, &packages, true);
	if (status != B_OK)
		return status;

	// an older file of the same package goes first; Haiku needs a moment to notice
	BDirectory directory(packages.Path());
	BEntry entry;
	BString prefix(package);
	prefix << "-";
	bool removed = false;
	while (directory.GetNextEntry(&entry) == B_OK) {
		char name[B_FILE_NAME_LENGTH];
		if (entry.GetName(name) == B_OK && strncmp(name, prefix.String(), prefix.Length()) == 0
				&& strstr(name, ".hpkg") != NULL) {
			entry.Remove();
			removed = true;
		}
	}
	if (removed)
		snooze(5000000);

	BPath target(packages);
	target.Append(file.Leaf());
	BFile source(file.Path(), B_READ_ONLY);
	BFile destination(target.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if ((status = source.InitCheck()) != B_OK || (status = destination.InitCheck()) != B_OK)
		return status;
	char buffer[65536];
	ssize_t count;
	while ((count = source.Read(buffer, sizeof(buffer))) > 0) {
		if (destination.Write(buffer, count) != count)
			return B_IO_ERROR;
	}
	SyncFile(target.Path());
	return count < 0 ? (status_t)count : B_OK;
}


bool
IsAppInstalled(const char* signature)
{
	entry_ref ref;
	return BRoster().FindApp(signature, &ref) == B_OK;
}


status_t
LaunchApp(const char* signature)
{
	return BRoster().Launch(signature);
}
