#include "WelcomeWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <TextView.h>

#include "App.h"
#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "WelcomeWindow"

static const uint32 kMsgClose = 'wlCl';


WelcomeWindow::WelcomeWindow(const BMessenger& target)
	:
	BWindow(BRect(100, 100, 500, 400), B_TRANSLATE("Welcome to Pantry"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE),
	fTarget(target)
{
	BTextView* text = new BTextView("guide");
	text->SetText(B_TRANSLATE(
		"Pantry looks after your music library.\n\n"
		"It reads the tags inside your files and the attributes Haiku keeps on them, "
		"finds albums on MusicBrainz, and shows what it would change next to what is there now. "
		"Nothing is written until you press a button, every change can be undone for 30 days, "
		"and a file is never left half written.\n\n"
		"Choose your music folder to begin. Pantry lists the albums it finds, and tells you which "
		"ones need attention."));
	text->MakeEditable(false);
	text->MakeSelectable(false);
	text->SetWordWrap(true);
	text->SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	text->SetExplicitMinSize(BSize(be_plain_font->Size() * 32, be_plain_font->Size() * 14));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(text)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(new BButton("later", B_TRANSLATE("Later"), new BMessage(kMsgClose)))
			.Add(new BButton("choose", B_TRANSLATE("Choose music folder" B_UTF8_ELLIPSIS),
				new BMessage(kMsgAddFolder)))
		.End()
	.End();
	CenterOnScreen();
}


void
WelcomeWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgAddFolder:
			fTarget.SendMessage(kMsgAddFolder);
			// fall through
		case kMsgClose:
			Quit();
			break;
		default:
			BWindow::MessageReceived(message);
	}
}

