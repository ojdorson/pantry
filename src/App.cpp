#include "App.h"

#include <Alert.h>
#include <Catalog.h>

#include <stdlib.h>

#include "Attributes.h"
#include "History.h"
#include "MainWindow.h"
#include "Messages.h"
#include "WelcomeWindow.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "App"


Settings gSettings;


App::App()
	:
	BApplication("application/x-vnd.OJDorson-Pantry")
{
}


void
App::ReadyToRun()
{
	LoadSettings(gSettings);
	RegisterAttributes();
	PurgeHistory();

	fWindow = new MainWindow();
	fWindow->Show();
	fWindow->PostMessage(kMsgRescan);

	// a rewrite that was cut short left a copy beside the library; it's cleared away
	// before anything else touches the files
	std::vector<BString> recovered = RecoverJournal();
	if (!recovered.empty()) {
		BString text(B_TRANSLATE("Pantry stopped in the middle of changing a file last time. "
			"The files are as they were before the change:"));
		for (const BString& line : recovered)
			text << "\n\n" << line;
		(new BAlert(B_TRANSLATE("Interrupted change"), text.String(), B_TRANSLATE("OK")))->Go(NULL);
	}

	if (!gSettings.welcomed) {
		gSettings.welcomed = true;
		SaveSettings(gSettings);
		(new WelcomeWindow(BMessenger(fWindow)))->Show();
	}
}


void
App::RefsReceived(BMessage* message)
{
	if (fWindow != NULL)
		fWindow->PostMessage(message);
}


int
main()
{
	setenv("LC_ALL", "en_US.UTF-8", 1);

	App app;
	app.Run();
	return 0;
}
