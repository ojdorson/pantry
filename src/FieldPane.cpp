#include "FieldPane.h"

#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <GroupLayout.h>

#include "Lists.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "FieldPane"


FieldPane::FieldPane(const char* name, bool showAttributes)
	:
	BView(name, 0),
	fShowAttributes(showAttributes)
{
	const float em = be_plain_font->Size();
	SetLayout(new BGroupLayout(B_VERTICAL, 0));

	fList = new BColumnListView("fields", B_NAVIGABLE, B_FANCY_BORDER);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Field"), em * 10, em * 6, em * 24,
		B_TRUNCATE_END), 0);
	fList->AddColumn(new BStringColumn(
		showAttributes ? B_TRANSLATE("In the file") : B_TRANSLATE("Current"),
		em * 20, em * 8, em * 80, B_TRUNCATE_END), 1);
	int32 column = 2;
	if (showAttributes) {
		fList->AddColumn(new BStringColumn(B_TRANSLATE("In attributes"), em * 20, em * 8,
			em * 80, B_TRUNCATE_END), column++);
	}
	fList->AddColumn(new MarkedColumn(B_TRANSLATE("Proposed match"), em * 20, em * 8, em * 80),
		column);
	fList->SetSortingEnabled(false);
	AddChild(fList);
}


void
FieldPane::SetRows(const std::vector<FieldRow>& rows)
{
	fList->Clear();
	for (const FieldRow& field : rows) {
		BRow* row = new BRow();
		int32 column = 0;
		row->SetField(new BStringField(field.label), column++);
		row->SetField(new BStringField(field.tag), column++);
		if (fShowAttributes)
			row->SetField(new BStringField(field.attribute), column++);
		row->SetField(new MarkedField(field.proposed, field.writes), column);
		fList->AddRow(row);
	}
}
