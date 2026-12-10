NAME = Pantry
TYPE = APP
APP_MIME_SIG = application/x-vnd.OJDorson-Pantry

SRCS = src/Attributes.cpp src/Fields.cpp src/History.cpp src/Indexes.cpp src/Payload.cpp \
	src/Process.cpp src/ReplayGain.cpp src/Cover.cpp src/Lists.cpp src/FolderListWindow.cpp src/AlbumArtView.cpp src/ReplayGainView.cpp src/QueryFile.cpp src/TagIO.cpp src/Writer.cpp \
	src/FieldPane.cpp src/Compare.cpp src/Layout.cpp src/Library.cpp src/MusicBrainz.cpp src/Matcher.cpp src/Organize.cpp src/Playlist.cpp src/Settings.cpp \
	src/App.cpp src/MainWindow.cpp src/IdentifyView.cpp src/FoldersView.cpp \
	src/HistoryView.cpp src/TodoView.cpp src/WelcomeWindow.cpp
RDEFS = Pantry.rdef

LIBS = be tracker translation localestub columnlistview shared tag $(STDCPPLIBS)
SYSTEM_INCLUDE_PATHS = /boot/system/develop/headers/private/interface \
	/boot/system/develop/headers/private/shared \
	/boot/system/develop/headers/private/storage \
	/boot/system/develop/headers

LOCALES = en

WARNINGS = ALL
DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine
