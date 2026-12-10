#ifndef LAYOUT_H
#define LAYOUT_H


#include <Message.h>
#include <StringList.h>


// A Tracker window layout, copied from a folder the user arranged. Only folders
// that directly contain audio files are ever given one.

// B_ENTRY_NOT_FOUND means Tracker hasn't saved a layout on the folder yet.
status_t ReadLayout(const char* folder, BMessage& layout);
bool HasLayout(const char* folder);
bool HoldsAudio(const char* folder);
// The folder and every folder below it that directly contains audio.
void FindAudioFolders(const char* folder, BStringList& folders);
// Whether the layout shows any audio or media attribute as a column.
bool HasMusicColumns(const BMessage& layout);
// Does nothing and returns B_NOT_ALLOWED for a folder without audio files.
status_t ApplyLayout(const char* folder, const BMessage& layout);


#endif
