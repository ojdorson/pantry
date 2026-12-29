#ifndef OFFER_APP_H
#define OFFER_APP_H


// The other apps of the suite, for opening or installing from inside an app.
struct SuiteApp {
	const char*	name;
	const char*	signature;
	const char*	package;		// the package's name, to replace an older file
	const char*	repository;		// "owner/name" on GitHub; its releases hold the .hpkg
};

extern const SuiteApp kDumbwaiterApp;
extern const SuiteApp kPantryApp;
extern const SuiteApp kCDMasherApp;

// Opens the app if it is installed. Otherwise asks, downloads the newest release into the
// temporary folder and installs it in ~/config/packages; if that fails, the releases page
// opens in the browser. Runs in its own thread and returns at once.
void OpenOrInstallApp(const SuiteApp& app);


#endif
