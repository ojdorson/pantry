#include "Lists.h"

#include <ControlLook.h>
#include <Font.h>
#include <ListView.h>
#include <Message.h>
#include <String.h>
#include <View.h>


CheckItem::CheckItem(const char* label, bool checked)
	:
	BListItem(),
	fLabel(label),
	fChecked(checked)
{
}


void
CheckItem::Update(BView* owner, const BFont* font)
{
	font_height height;
	font->GetHeight(&height);
	SetHeight(ceilf(height.ascent + height.descent + height.leading) + 4);
	SetWidth(owner->Bounds().Width());
}


// Every other row is a shade darker, as in a BColumnListView.
static rgb_color
RowBackground(BView* owner, BListItem* item)
{
	if (item->IsSelected())
		return ui_color(B_LIST_SELECTED_BACKGROUND_COLOR);
	rgb_color background = ui_color(B_LIST_BACKGROUND_COLOR);
	BListView* list = dynamic_cast<BListView*>(owner);
	if (list != NULL && list->IndexOf(item) % 2 == 1)
		return tint_color(background, 1.04);
	return background;
}


void
CheckItem::DrawItem(BView* owner, BRect frame, bool complete)
{
	rgb_color background = RowBackground(owner, this);
	rgb_color text = IsSelected() ? ui_color(B_LIST_SELECTED_ITEM_TEXT_COLOR)
		: ui_color(B_LIST_ITEM_TEXT_COLOR);
	owner->SetHighColor(background);
	owner->FillRect(frame);

	font_height height;
	owner->GetFontHeight(&height);
	float size = ceilf(height.ascent + height.descent);
	BRect box(frame.left + 4, frame.top + (frame.Height() - size) / 2, frame.left + 4 + size,
		frame.top + (frame.Height() - size) / 2 + size);
	be_control_look->DrawCheckBox(owner, box, frame, background, fChecked ? BControlLook::B_ACTIVATED : 0);

	owner->SetHighColor(text);
	owner->SetLowColor(background);
	owner->DrawString(fLabel.String(), BPoint(box.right + 6, frame.top + 2 + height.ascent));
}


CheckList::CheckList(const char* name, BMessage* toggled)
	:
	BListView(name),
	fToggled(toggled)
{
}


CheckList::~CheckList()
{
	delete fToggled;
}


void
CheckList::MouseDown(BPoint where)
{
	int32 index = IndexOf(where);
	CheckItem* item = dynamic_cast<CheckItem*>(ItemAt(index));
	if (item == NULL)
		return;
	item->SetChecked(!item->Checked());
	InvalidateItem(index);
	BMessage message(*fToggled);
	message.AddInt32("index", index);
	message.AddBool("checked", item->Checked());
	Invoke(&message);
}


void
MarkItem::DrawItem(BView* owner, BRect frame, bool complete)
{
	BFont saved;
	owner->GetFont(&saved);
	if (fMarked) {
		BFont bold(saved);
		bold.SetFace(B_BOLD_FACE);
		owner->SetFont(&bold);
	}
	rgb_color background = RowBackground(owner, this);
	owner->SetHighColor(background);
	owner->FillRect(frame);
	owner->SetHighColor(IsSelected() ? ui_color(B_LIST_SELECTED_ITEM_TEXT_COLOR)
		: ui_color(B_LIST_ITEM_TEXT_COLOR));
	owner->SetLowColor(background);
	font_height height;
	owner->GetFontHeight(&height);
	BString text(Text());
	float room = frame.Width() - be_control_look->DefaultLabelSpacing() * 2;
	owner->TruncateString(&text, B_TRUNCATE_END, room);
	owner->DrawString(text.String(), BPoint(frame.left + be_control_look->DefaultLabelSpacing(),
		frame.top + (frame.Height() - (height.ascent + height.descent)) / 2 + height.ascent));
	owner->SetFont(&saved);
}


MarkedColumn::MarkedColumn(const char* title, float width, float minWidth, float maxWidth,
	alignment align)
	:
	BStringColumn(title, width, minWidth, maxWidth, B_TRUNCATE_END, align)
{
}


void
MarkedColumn::DrawField(BField* field, BRect rect, BView* parent)
{
	MarkedField* marked = dynamic_cast<MarkedField*>(field);
	BFont saved;
	parent->GetFont(&saved);
	if (marked != NULL && marked->Marked()) {
		BFont bold(saved);
		bold.SetFace(B_BOLD_FACE);
		parent->SetFont(&bold);
	}
	BStringColumn::DrawField(field, rect, parent);
	parent->SetFont(&saved);
}
