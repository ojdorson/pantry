#ifndef SETTINGS_H
#define SETTINGS_H


#include <Rect.h>
#include <String.h>

#include <vector>


struct Settings {
	std::vector<BString>	folders;			// the library
	std::vector<BString>	hidden;				// library folders not being worked on
	int32					id3Version = 3;		// 3 = ID3v2.3, 4 = ID3v2.4, for files without tags
	int32					losslessCover = 1200;	// longest side of embedded art, 0 keeps it
	int32					lossyCover = 600;
	bool					saveCover = false;	// also keep the original in the album folder
	bool					twins = true;		// write both the Audio: and Media: attributes
	BString					compilations = "Compilations";
	bool					welcomed = false;
	bool					backupAsked = false;	// the back-up-first reminder was shown
	BRect					frame;				// the main window; invalid until first closed
	float					weights[5] = { 2, 3, 4, 1, 4 };	// the dividers: three lists, then selection and tabs
};

void LoadSettings(Settings& settings);
void SaveSettings(const Settings& settings);


#endif
