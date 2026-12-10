#ifndef QUERY_FILE_H
#define QUERY_FILE_H


#include <Entry.h>
#include <String.h>


// Saves a query the way Tracker does, in Pantry's cache folder, so that opening it
// runs it on every volume that can search. An earlier query with the same name is
// replaced.
status_t WriteQueryFile(const BString& name, const BString& predicate, entry_ref& ref);

// Has Tracker open it.
void OpenInTracker(const entry_ref& ref);

// Whether any drive that can search has an index for the attribute at the start of
// a predicate. Without one the query finds nothing, however many files carry it.
bool AnyDriveIndexes(const BString& predicate);


#endif
