#ifndef FIELD_PANE_H
#define FIELD_PANE_H


#include <String.h>
#include <View.h>

#include <vector>


class BColumnListView;


// One line of a comparison: what the file says, and what a match would make it.
struct FieldRow {
	BString	label;
	BString	tag;			// what the tags say
	BString	attribute;		// what the attributes say; only shown when showAttributes
	BString	proposed;
	bool	changed = false;	// the proposal differs from what the tags say
	bool	writes = false;		// something, in the tags or the attributes, would be written
};


// A list of fields: what the file says beside what a match would make it, in bold where
// something would be written.
class FieldPane : public BView {
public:
							FieldPane(const char* name, bool showAttributes);

			void			SetRows(const std::vector<FieldRow>& rows);

private:
			BColumnListView*	fList;
			bool			fShowAttributes;
};


#endif
