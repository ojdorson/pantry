#ifndef GENRES_WINDOW_H
#define GENRES_WINDOW_H


#include <Messenger.h>
#include <Window.h>


// The shared genre list in a window of its own.
class GenresWindow : public BWindow {
public:
							GenresWindow(const BMessenger& changed);
};


#endif
