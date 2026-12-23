#include "GenresWindow.h"

#include <Catalog.h>
#include <LayoutBuilder.h>

#include "GenreEditor.h"
#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "GenresWindow"


GenresWindow::GenresWindow(const BMessenger& changed)
	:
	BWindow(BRect(100, 100, 700, 600), B_TRANSLATE("Genres"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS | B_NOT_ZOOMABLE)
{
	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new GenreEditor(changed, kMsgGenresChanged))
	.End();
	ResizeTo(be_plain_font->Size() * 56, be_plain_font->Size() * 36);
	CenterOnScreen();
}
