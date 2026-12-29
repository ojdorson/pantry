#ifndef INSTALL_H
#define INSTALL_H


#include <Path.h>
#include <String.h>


// A package file attached to the newest release of a GitHub repository.
struct PackageAsset {
	BString	tag;		// the release's tag
	BString	name;		// the file's name
	BString	url;		// where it is downloaded from
	int64	size = 0;
};

// Finds the newest release of "owner/name" and its x86_64 .hpkg. The repository has to be
// public; B_ENTRY_NOT_FOUND means no release or no package in it.
status_t FindLatestPackage(const char* repository, PackageAsset& asset);

// Downloads the package into the system temporary folder. The caller deletes the file.
status_t DownloadPackage(const PackageAsset& asset, BPath& file);

// Puts the package where Haiku activates it (~/config/packages), replacing an older file of
// the same package. Haiku installs it a moment later.
status_t InstallPackage(const BPath& file, const char* package);

// Whether an app with this signature is installed, and starting it.
bool IsAppInstalled(const char* signature);
status_t LaunchApp(const char* signature);


#endif
