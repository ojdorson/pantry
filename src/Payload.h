#ifndef PAYLOAD_H
#define PAYLOAD_H


#include <SupportDefs.h>


// A fingerprint of the audio inside a file, leaving out the tags and everything else
// that writing tags may change. Used to prove a rewrite left the sound as it was.
// B_NOT_SUPPORTED for a kind of file that can't be read this way.
status_t PayloadHash(const char* path, uint64& hash, int64& bytes);


#endif
