/*
 * Copyright 2026 OJ Dorson
 * Distributed under the terms of the MIT License.
 */
#ifndef OPEN_GUIDE_H
#define OPEN_GUIDE_H


#include <Entry.h>
#include <FindDirectory.h>
#include <Path.h>
#include <Roster.h>
#include <String.h>


// Opens an app's user guide in the browser the user prefers. The guide is the page
// documentation/packages/<package>/index.html that the app's package installs, in the
// system or the user documentation folder.
//
// "section" is optional: the text of a "##" or "###" heading of the guide, where the page opens.
// Returns false if the guide isn't installed, for instance when running from the build folder.
inline bool
OpenGuide(const char* package, const char* section = NULL)
{
	// installed for everyone, or for one user (a package copied into ~/config/packages)
	const directory_which places[] = { B_SYSTEM_DOCUMENTATION_DIRECTORY,
		B_USER_DOCUMENTATION_DIRECTORY };
	BPath path;
	bool found = false;
	for (size_t i = 0; i < sizeof(places) / sizeof(places[0]) && !found; i++) {
		if (find_directory(places[i], &path) != B_OK)
			continue;
		path.Append("packages");
		path.Append(package);
		path.Append("index.html");
		found = BEntry(path.Path()).Exists();
	}
	if (!found)
		return false;

	BString address("file://");
	address << path.Path();
	if (section != NULL) {
		// the page marks each heading with its text in lower case, other characters as "-"
		BString anchor;
		bool dash = false;
		for (const char* c = section; *c != '\0'; c++) {
			char lower = (*c >= 'A' && *c <= 'Z') ? *c + 'a' - 'A' : *c;
			if ((lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9')) {
				if (dash && anchor.Length() > 0)
					anchor << '-';
				dash = false;
				anchor << lower;
			} else
				dash = true;
		}
		address << '#' << anchor;
	}

	const char* arguments[] = { address.String() };
	return be_roster->Launch("text/html", 1, arguments) == B_OK;
}


#endif
