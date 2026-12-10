#ifndef LISTS_H
#define LISTS_H


#include <ColumnTypes.h>
#include <ListItem.h>
#include <ListView.h>


// A list row with a check box in front of its label.
class CheckItem : public BListItem {
public:
							CheckItem(const char* label, bool checked);

			bool			Checked() const { return fChecked; }
			void			SetChecked(bool checked) { fChecked = checked; }

	virtual	void			DrawItem(BView* owner, BRect frame, bool complete = false);
	virtual	void			Update(BView* owner, const BFont* font);

private:
			BString			fLabel;
			bool			fChecked;
};


// A list of CheckItems; a click on a row flips its box and tells the target.
class CheckList : public BListView {
public:
							CheckList(const char* name, BMessage* toggled);
							~CheckList();

	virtual	void			MouseDown(BPoint where);

private:
			BMessage*		fToggled;
};


// A row that can be shown in bold, to point out what needs a look.
class MarkItem : public BStringItem {
public:
							MarkItem(const char* text) : BStringItem(text) {}

			bool			Marked() const { return fMarked; }
			void			SetMarked(bool marked) { fMarked = marked; }

	virtual	void			DrawItem(BView* owner, BRect frame, bool complete = false);

private:
			bool			fMarked = false;
};


class MarkedField : public BStringField {
public:
							MarkedField(const char* text, bool marked)
								: BStringField(text), fMarked(marked) {}

			bool			Marked() const { return fMarked; }

private:
			bool			fMarked;
};


class MarkedColumn : public BStringColumn {
public:
							MarkedColumn(const char* title, float width, float minWidth,
								float maxWidth, alignment align = B_ALIGN_LEFT);

	virtual	void			DrawField(BField* field, BRect rect, BView* parent);
};


#endif
