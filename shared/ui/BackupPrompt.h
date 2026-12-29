#ifndef BACKUP_PROMPT_H
#define BACKUP_PROMPT_H


// Suggests backing the library up with Dumbwaiter, at most about once a week across all the
// suite's apps, only when albums were added to the library since the last time, and never
// again once the person says so. Call it when something has just
// finished or is about to change many files; it decides whether to speak. It runs in its
// own thread and returns at once.
void OfferBackup(const char* appName);


#endif
