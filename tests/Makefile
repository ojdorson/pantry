NAME = pantry-test
TYPE = APP
APP_MIME_SIG = application/x-vnd.OJDorson-PantryTest

CORE = Attributes Fields History Indexes Payload Process ReplayGain Cover QueryFile TagIO Writer Library \
	MusicBrainz Matcher Organize Playlist Layout Settings
SRCS = $(addprefix ../src/, $(addsuffix .cpp, $(CORE))) pantry-test.cpp
LIBS = be tracker shared tag $(STDCPPLIBS)
SYSTEM_INCLUDE_PATHS = /boot/system/develop/headers/private/shared \
	/boot/system/develop/headers/private/storage \
	/boot/system/develop/headers
LOCAL_INCLUDE_PATHS = ../src
COMPILER_FLAGS = -DPANTRY_FAULTS
WARNINGS = ALL
DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine
