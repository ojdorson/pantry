NAME = pantry-test
TYPE = APP
APP_MIME_SIG = application/x-vnd.OJDorson-PantryTest

APP = History Indexes ReplayGain Cover QueryFile Writer Library \
	MusicBrainz Matcher GapFill Reverify Discogs Combine Organize Playlist Layout Settings
CORE = ../../mediamise-core
SRCS = $(addprefix ../src/, $(addsuffix .cpp, $(APP))) \
	$(CORE)/tags/Attributes.cpp $(CORE)/tags/Fields.cpp $(CORE)/tags/Payload.cpp \
	$(CORE)/tags/Process.cpp $(CORE)/tags/TagIO.cpp $(CORE)/suite/Suite.cpp $(CORE)/verify/AccurateRip.cpp $(CORE)/verify/CTDB.cpp $(CORE)/genres/Genres.cpp $(CORE)/genres/DefaultGenres.cpp pantry-test.cpp
LIBS = be z translation tracker shared tag $(STDCPPLIBS)
SYSTEM_INCLUDE_PATHS = /boot/system/develop/headers/private/shared \
	/boot/system/develop/headers/private/storage \
	/boot/system/develop/headers
LOCAL_INCLUDE_PATHS = ../src $(CORE)/tags $(CORE)/suite $(CORE)/genres $(CORE)/verify
COMPILER_FLAGS = -DPANTRY_FAULTS
WARNINGS = ALL
DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine
