#ifndef SUITE_H
#define SUITE_H

#include <functional>
#include <string>
#include <vector>


// Settings the music apps share, so the one installed first sets them and the others follow.
// They live in one folder, "MediaMise", in the user settings folder. MEDIAMISE_SETTINGS moves
// it. An app run with a private settings folder (for tests) gets a private suite folder and
// never imports.
struct SuiteSetup {
	// A private settings folder; empty for the real one.
	std::string							privateFolder;
	// The folders an app knew before there was a shared file, if it has any.
	std::function<std::vector<std::string>()>	importOwnFolders;
};

void SuiteConfigure(const SuiteSetup& setup);

std::string SuiteFolder();

// The folders that hold the library. When the shared file doesn't exist yet it is made from
// what the apps already know: the calling app's own old list, then CD Masher's folders.
std::vector<std::string> LibraryRoots();
bool SaveLibraryRoots(const std::vector<std::string>& roots);

// The Discogs token, shared by the apps. Taken from CD Masher's settings the first time.
std::string DiscogsToken();
bool SaveDiscogsToken(const std::string& token);

// The user's own genres, one per line, "Parent > Genre" for a sub-genre.
std::vector<std::string> UserGenres();
bool SaveUserGenres(const std::vector<std::string>& lines);

// Whether the apps replace the genres they find with the shared list's. Off unless the person
// turned it on; one choice for every app.
bool UseGenreList();
bool SaveUseGenreList(bool use);

// How requests name the app ("Pantry/0.1"); each app sets it once at start.
void SetSuiteAgent(const std::string& agent);
std::string SuiteAgent();

#endif
