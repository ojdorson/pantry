#ifndef PROCESS_H
#define PROCESS_H


#include <String.h>

#include <atomic>
#include <functional>
#include <vector>


// Runs a program without a shell, so file names and tags are never interpreted.
// Standard output goes to sink; the tail of standard error is kept in errors.
status_t RunProcess(const std::vector<BString>& arguments,
	const std::function<void(const void*, size_t)>& sink, BString* errors,
	const std::atomic<bool>* cancel);


// Writes a finished file's data to the disk. BFS journals names and attributes but not file
// contents, so without this a power cut can leave a renamed file with nothing in it.
void SyncFile(const char* path);


#endif
