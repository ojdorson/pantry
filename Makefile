NAME = Pantry
TYPE = APP
APP_MIME_SIG = application/x-vnd.OJDorson-Pantry

CORE = ../mediamise-core
SRCS = $(CORE)/tags/Attributes.cpp $(CORE)/tags/Fields.cpp $(CORE)/tags/Payload.cpp \
	$(CORE)/tags/Process.cpp $(CORE)/tags/TagIO.cpp $(CORE)/suite/Suite.cpp \
	$(CORE)/ui/BackupPrompt.cpp $(CORE)/ui/OfferApp.cpp $(CORE)/suite/Install.cpp $(CORE)/ui/GenreEditor.cpp $(CORE)/ui/GuideView.cpp $(CORE)/ui/UserGuideWindow.cpp $(CORE)/genres/Genres.cpp $(CORE)/genres/DefaultGenres.cpp \
	src/GenreView.cpp src/GapFill.cpp src/GapView.cpp src/Discogs.cpp src/Combine.cpp src/AdvancedWindow.cpp src/DuplicatesView.cpp src/Reverify.cpp src/VerifyView.cpp $(CORE)/verify/AccurateRip.cpp $(CORE)/verify/CTDB.cpp \
	src/History.cpp src/Indexes.cpp src/ReplayGain.cpp src/Cover.cpp src/Lists.cpp src/FolderListWindow.cpp src/AlbumArtView.cpp src/ReplayGainView.cpp src/QueryFile.cpp src/Writer.cpp \
	src/FieldPane.cpp src/Compare.cpp src/Layout.cpp src/Library.cpp src/MusicBrainz.cpp src/Matcher.cpp src/Organize.cpp src/Playlist.cpp src/PreferencesWindow.cpp src/Settings.cpp \
	src/App.cpp src/MainWindow.cpp src/IdentifyView.cpp src/FoldersView.cpp \
	src/HistoryView.cpp src/TodoView.cpp src/WelcomeWindow.cpp
RDEFS = Pantry.rdef

LIBS = be z tracker translation localestub columnlistview shared tag $(STDCPPLIBS)
LOCAL_INCLUDE_PATHS = $(CORE)/tags $(CORE)/suite $(CORE)/genres $(CORE)/verify $(CORE)/ui
SYSTEM_INCLUDE_PATHS = /boot/system/develop/headers/private/interface \
	/boot/system/develop/headers/private/shared \
	/boot/system/develop/headers/private/storage \
	/boot/system/develop/headers

LOCALES = en

WARNINGS = ALL
DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine
