#ifndef WELCOME_WINDOW_H
#define WELCOME_WINDOW_H


#include <Messenger.h>
#include <Window.h>


class WelcomeWindow : public BWindow {
public:
							WelcomeWindow(const BMessenger& target);

	virtual	void			MessageReceived(BMessage* message);

private:
			BMessenger		fTarget;
};


#endif
