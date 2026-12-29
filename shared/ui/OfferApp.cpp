#include "OfferApp.h"

#include <Alert.h>
#include <Catalog.h>
#include <Entry.h>
#include <OS.h>
#include <Path.h>
#include <String.h>
#include <Url.h>

#include "Install.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "OfferApp"


const SuiteApp kDumbwaiterApp = { "Dumbwaiter", "application/x-vnd.OJDorson-Dumbwaiter",
	"dumbwaiter", "ojdorson/dumbwaiter" };
const SuiteApp kPantryApp = { "Pantry", "application/x-vnd.OJDorson-Pantry", "pantry",
	"ojdorson/pantry" };
const SuiteApp kCDMasherApp = { "CD Masher", "application/x-vnd.OJDorson-CDMasher", "cdmasher",
	"ojdorson/cd-masher" };


static void
Tell(const BString& text)
{
	(new BAlert("", text.String(), B_TRANSLATE("OK")))->Go();
}


static void
OpenReleasesPage(const SuiteApp& app, const BString& why)
{
	BString text(why);
	text << " " << B_TRANSLATE("The releases page will open in your browser.");
	Tell(text);
	BString page;
	page.SetToFormat("https://github.com/%s/releases", app.repository);
	BUrl url(page.String(), false);
	url.OpenWithPreferredApplication();
}


static int32
Run(void* data)
{
	const SuiteApp* app = (const SuiteApp*)data;
	BString name(app->name);

	if (IsAppInstalled(app->signature)) {
		BString text;
		if (LaunchApp(app->signature) != B_OK) {
			text.SetToFormat(B_TRANSLATE("%s could not be opened."), name.String());
			Tell(text);
		}
		return 0;
	}

	PackageAsset asset;
	if (FindLatestPackage(app->repository, asset) != B_OK) {
		BString why;
		why.SetToFormat(B_TRANSLATE("The latest %s could not be found automatically."),
			name.String());
		OpenReleasesPage(*app, why);
		return 0;
	}
	BString confirm;
	confirm.SetToFormat(B_TRANSLATE("%s is not installed. Download %s %s (%.1f MB) and install "
		"it? It is put in your packages folder and Haiku activates it."), name.String(),
		name.String(), asset.tag.String(), asset.size / 1048576.0);
	BAlert* ask = new BAlert("", confirm.String(), B_TRANSLATE("Cancel"),
		B_TRANSLATE("Install"));
	ask->SetShortcut(0, B_ESCAPE);
	if (ask->Go() != 1)
		return 0;

	BPath file;
	if (DownloadPackage(asset, file) != B_OK) {
		OpenReleasesPage(*app, B_TRANSLATE("The download did not work."));
		return 0;
	}
	status_t status = InstallPackage(file, app->package);
	BEntry(file.Path()).Remove();
	if (status != B_OK) {
		OpenReleasesPage(*app, B_TRANSLATE("It could not be put in the packages folder."));
		return 0;
	}
	BString done;
	done.SetToFormat(B_TRANSLATE("%s is installed. It's in the Applications menu of the "
		"Deskbar in a moment."), name.String());
	Tell(done);
	return 0;
}


void
OpenOrInstallApp(const SuiteApp& app)
{
	thread_id thread = spawn_thread(Run, "open or install", B_NORMAL_PRIORITY, (void*)&app);
	if (thread >= 0)
		resume_thread(thread);
}
