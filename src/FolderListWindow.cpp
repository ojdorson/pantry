#include "FolderListWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <ScrollView.h>
#include <StringItem.h>

#include "App.h"
#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "FolderListWindow"


const uint32 kRemoveSelected = 'rmSl';
const uint32 kSelectionChanged = 'slCh';


FolderListWindow::FolderListWindow(const BMessenger& main)
	:
	BWindow(BRect(120, 120, 560, 380), B_TRANSLATE("Library folders"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fMain(main)
{
	fList = new BListView("folders");
	fList->SetSelectionMessage(new BMessage(kSelectionChanged));
	fRemove = new BButton("remove", B_TRANSLATE("Remove"), new BMessage(kRemoveSelected));
	fRemove->SetEnabled(false);
	BScrollView* scroll = new BScrollView("scroll", fList, 0, false, true, B_FANCY_BORDER);
	scroll->SetExplicitMinSize(BSize(be_plain_font->Size() * 30, be_plain_font->Size() * 10));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(scroll)
		.AddGroup(B_HORIZONTAL)
			.Add(new BButton("add", B_TRANSLATE("Add" B_UTF8_ELLIPSIS), new BMessage(kMsgAddFolder)))
			.Add(fRemove)
			.AddGlue()
		.End();
	Refresh();
}


void
FolderListWindow::Refresh()
{
	if (!LockLooper())
		return;
	while (BListItem* item = fList->RemoveItem((int32)0))
		delete item;
	for (const BString& folder : gSettings.folders)
		fList->AddItem(new BStringItem(folder.String()));
	fRemove->SetEnabled(false);
	UnlockLooper();
}


bool
FolderListWindow::QuitRequested()
{
	Hide();
	return false;
}


void
FolderListWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgAddFolder:
			fMain.SendMessage(message);
			break;

		case kSelectionChanged:
			fRemove->SetEnabled(fList->CurrentSelection() >= 0);
			break;

		case kRemoveSelected:
		{
			int32 index = fList->CurrentSelection();
			if (index < 0)
				break;
			BMessage remove(kMsgRemoveFolder);
			remove.AddString("folder", gSettings.folders[index]);
			fMain.SendMessage(&remove);
			break;
		}

		default:
			BWindow::MessageReceived(message);
	}
}
