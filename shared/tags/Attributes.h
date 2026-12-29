#ifndef ATTRIBUTES_H
#define ATTRIBUTES_H


#include <Node.h>
#include <String.h>

#include "Fields.h"


// The Haiku attributes of an audio file, as Pantry sees them.
struct AttributeState {
	FieldSet	values;					// the field's own name, else its twin
	bool		twinDiffers[F_COUNT] = {};	// both names exist and disagree
	BString		synced;					// what the two sides held when last in agreement
	BString		status;					// Pantry:Status
	BString		reason;					// Pantry:Reason
	int32		confidence = -1;		// Pantry:Confidence, 0 to 100
};

status_t ReadAttributes(BNode& node, AttributeState& state);

// Sets every field with a value in "values" (kRemove takes it away). With twins on, the
// other prefix of a field is kept in step. A value that is already there isn't written
// again. changed says how many attributes were written.
status_t WriteAttributes(BNode& node, const FieldSet& values, bool twins, int32* changed = NULL);

// What Pantry decided about a file; an empty status clears all four.
status_t WriteState(BNode& node, const BString& status, int32 confidence,
	const BString& reason, const BString& synced);

// Adds the attributes Pantry writes to the audio type, so Tracker offers them as columns.
status_t RegisterAttributes();


#endif
