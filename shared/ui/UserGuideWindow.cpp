#include "UserGuideWindow.h"

#include <Catalog.h>
#include <File.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <Path.h>
#include <PathFinder.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <String.h>

#include "GuideView.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "UserGuideWindow"


enum {
	kMsgSection = 'ugSe'
};


UserGuideWindow::UserGuideWindow(const char* appName, const char* package)
	:
	BWindow(BRect(0, 0, 100, 100), "", B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS)
{
	BString title(B_TRANSLATE("%app% user guide"));
	title.ReplaceFirst("%app%", appName);
	SetTitle(title);
	float em = be_plain_font->Size();
	fSections = new BListView("sections");
	fSections->SetSelectionMessage(new BMessage(kMsgSection));
	BScrollView* list = new BScrollView("list", fSections, 0, false, true, B_NO_BORDER);
	list->SetExplicitMinSize(BSize(em * 15, B_SIZE_UNSET));
	list->SetExplicitMaxSize(BSize(em * 15, B_SIZE_UNLIMITED));
	fGuide = new GuideView();
	BScrollView* page = new BScrollView("page", fGuide, 0, false, true, B_NO_BORDER);
	page->SetExplicitMinSize(BSize(em * 25, em * 20));

	BLayoutBuilder::Group<>(this, B_HORIZONTAL, 1)
		.SetInsets(0, 0, -1, -1)
		.Add(list)
		.Add(page);

	ResizeTo(em * 70, em * 60);
	CenterOnScreen();
	MoveOnScreen();

	BPathFinder finder;
	BPath path;
	BString guide;
	BString where("packages/");
	where << package << "/user-guide.md";
	if (finder.FindPath(B_FIND_PATH_DOCUMENTATION_DIRECTORY, where.String(), path) == B_OK) {
		BFile file(path.Path(), B_READ_ONLY);
		off_t size = 0;
		if (file.InitCheck() == B_OK && file.GetSize(&size) == B_OK) {
			ssize_t read = file.Read(guide.LockBuffer(size), size);
			guide.UnlockBuffer(read > 0 ? read : 0);
		}
	}
	if (guide.IsEmpty()) {
		guide = B_TRANSLATE("The user guide wasn't found. It's installed with the app's "
			"package.");
	} else
		path.GetParent(&path);
	fGuide->SetGuide(guide, path.Path());
	for (int32 i = 0; i < fGuide->CountSections(); i++)
		fSections->AddItem(new BStringItem(fGuide->SectionName(i)));
	fGuide->MakeFocus();
}


void
UserGuideWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgGuideShow:
			Activate();
			if (message->HasString("section"))
				fGuide->ShowHeading(message->GetString("section", ""));
			break;

		case kMsgSection:
			fGuide->ShowSection(fSections->CurrentSelection());
			break;

		default:
			BWindow::MessageReceived(message);
	}
}
