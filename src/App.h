#ifndef APP_H
#define APP_H


#include <Application.h>

#include "Settings.h"


extern Settings gSettings;

class MainWindow;


class App : public BApplication {
public:
							App();

	virtual	void			ReadyToRun();
	virtual	void			RefsReceived(BMessage* message);

private:
			MainWindow*		fWindow = NULL;
};


#endif
