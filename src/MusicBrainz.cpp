#include "MusicBrainz.h"

#include <Autolock.h>
#include <Locker.h>
#include <Message.h>
#include <File.h>
#include <FindDirectory.h>
#include <Directory.h>
#include <OS.h>
#include <Path.h>

#include <sys/stat.h>
#include <time.h>

#include <private/shared/Json.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "Process.h"
#include "Version.h"


// MusicBrainz asks apps to say who to contact, and for no more than a request a second
static const char* kUserAgent = PANTRY_AGENT " ( development@thedorsons.com )";
static const bigtime_t kMusicBrainzGap = 1100000;
static const int kAttempts = 6;


static void
WaitForMusicBrainz()
{
	static BLocker sLock("musicbrainz");
	static bigtime_t sNext = 0;
	BAutolock locker(sLock);
	bigtime_t now = system_time();
	if (now < sNext)
		snooze(sNext - now);
	sNext = system_time() + kMusicBrainzGap;
}


static status_t
Fetch(const BString& url, BMessage& reply)
{
	std::vector<BString> arguments = { "curl", "--silent", "--location", "--max-time", "30",
		"--user-agent", kUserAgent, "--write-out", "%{stderr}%{http_code}", url };
	for (int attempt = 0; attempt < kAttempts; attempt++) {
		WaitForMusicBrainz();
		BString body, code;
		status_t status = RunProcess(arguments, [&](const void* data, size_t size) {
			body.Append((const char*)data, size);
		}, &code, NULL);
		if (status == B_OK && code == "200") {
			reply.MakeEmpty();
			return BPrivate::BJson::Parse(body, reply);
		}
		if (code == "404")
			return B_ENTRY_NOT_FOUND;
		if (code != "503" && code != "429")
			return B_IO_ERROR;
		if (attempt + 1 < kAttempts)
			snooze((attempt + 1) * 2000000LL);
	}
	return B_BUSY;
}


static BString
String(const BMessage& message, const char* name)
{
	BString value;
	message.FindString(name, &value);
	return value;
}


static BMessage
Object(const BMessage& message, const char* name)
{
	BMessage value;
	message.FindMessage(name, &value);
	return value;
}


static std::vector<BMessage>
Array(const BMessage& message, const char* name)
{
	std::vector<BMessage> items;
	BMessage array = Object(message, name);
	for (int32 i = 0;; i++) {
		BString key;
		key << i;
		BMessage item;
		if (array.FindMessage(key.String(), &item) != B_OK)
			break;
		items.push_back(item);
	}
	return items;
}


static int32
Number(const BMessage& message, const char* name)
{
	double value = 0;
	if (message.FindDouble(name, &value) != B_OK)
		return 0;
	return (int32)value;
}


static BString
ArtistCredit(const BMessage& message, BString* firstID)
{
	BString credit;
	for (const BMessage& part : Array(message, "artist-credit")) {
		credit << String(part, "name") << String(part, "joinphrase");
		if (firstID != NULL && firstID->IsEmpty())
			*firstID = String(Object(part, "artist"), "id");
	}
	return credit;
}


// Composers belong to the works a recording is a performance of.
static BString
Composers(const BMessage& recording)
{
	BString composers, writers;
	for (const BMessage& performance : Array(recording, "relations")) {
		for (const BMessage& credit : Array(Object(performance, "work"), "relations")) {
			BString type = String(credit, "type");
			BString* list = type == "composer" ? &composers : type == "writer" ? &writers : NULL;
			BString name = String(Object(credit, "artist"), "name");
			if (list == NULL || name.IsEmpty())
				continue;
			BString wrapped = BString(", ") << *list << ", ";
			if (wrapped.FindFirst(BString(", ") << name << ", ") >= 0)
				continue;
			if (!list->IsEmpty())
				*list << ", ";
			*list << name;
		}
	}
	return composers.IsEmpty() ? writers : composers;
}


static void
ReadRelease(const BMessage& source, MBRelease& release)
{
	release.id = String(source, "id");
	release.title = String(source, "title");
	release.artist = ArtistCredit(source, &release.artistID);
	release.date = String(source, "date");
	release.country = String(source, "country");
	release.status = String(source, "status");
	BMessage group = Object(source, "release-group");
	release.groupID = String(group, "id");
	release.type = String(group, "primary-type");
	release.originalDate = String(group, "first-release-date");
	int32 bestVotes = 0;
	for (const BMessage& genre : Array(group, "genres")) {
		int32 votes = Number(genre, "count");
		if (release.genre.IsEmpty() || votes > bestVotes) {
			release.genre = String(genre, "name");
			bestVotes = votes;
		}
	}
	// Haiku's own genres are written as words with capitals: Funk, Hip Hop
	bool start = true;
	for (int32 i = 0; i < release.genre.Length(); i++) {
		char c = release.genre[i];
		if (start && c >= 'a' && c <= 'z')
			release.genre.SetByteAt(i, c - 'a' + 'A');
		start = c == ' ' || c == '-';
	}
	release.score = Number(source, "score");

	std::vector<BMessage> media = Array(source, "media");
	release.discCount = media.empty() ? 1 : (int32)media.size();
	release.tracks.clear();
	int32 disc = 0;
	for (const BMessage& medium : media) {
		disc++;
		int32 position = Number(medium, "position");
		if (position > 0)
			disc = position;
		std::vector<BMessage> entries = Array(medium, "tracks");
		// a hidden track before the first is kept apart, as the "pregap", and numbered 0
		BMessage pregap = Object(medium, "pregap");
		bool hidden = !String(pregap, "id").IsEmpty();
		if (hidden)
			entries.insert(entries.begin(), pregap);
		for (const BMessage& entry : entries) {
			MBTrack track;
			track.disc = disc;
			track.position = hidden && &entry == &entries.front() ? 0 : Number(entry, "position");
			track.title = String(entry, "title");
			track.trackID = String(entry, "id");
			track.lengthMs = Number(entry, "length");
			BMessage recording = Object(entry, "recording");
			track.recordingID = String(recording, "id");
			track.composer = Composers(recording);
			track.isrc = String(Object(recording, "isrcs"), "0");
			track.artist = ArtistCredit(entry, &track.artistID);
			if (track.artist.IsEmpty())
				track.artist = ArtistCredit(recording, &track.artistID);
			release.tracks.push_back(track);
		}
	}
}


status_t
FetchRelease(const BString& id, MBRelease& release)
{
	BString url("https://musicbrainz.org/ws/2/release/");
	url << id << "?fmt=json&inc=recordings+artist-credits+release-groups+isrcs+genres+artist-rels"
		"+work-rels+recording-level-rels+work-level-rels";
	BMessage reply;
	BPath cached;
	if (find_directory(B_USER_CACHE_DIRECTORY, &cached) == B_OK
		&& cached.Append("Pantry/releases") == B_OK && create_directory(cached.Path(), 0755) == B_OK
		&& cached.Append(id.String()) == B_OK) {
		// a release rarely changes: a month-old copy answers without asking MusicBrainz
		struct stat st;
		BFile file(cached.Path(), B_READ_ONLY);
		if (stat(cached.Path(), &st) == 0 && time(NULL) - st.st_mtime < 30 * 86400
			&& file.InitCheck() == B_OK && reply.Unflatten(&file) == B_OK) {
			ReadRelease(reply, release);
			return B_OK;
		}
		reply.MakeEmpty();
	}
	status_t status = Fetch(url, reply);
	if (status == B_OK) {
		if (cached.InitCheck() == B_OK && cached.Leaf() != NULL && id == cached.Leaf()) {
			BFile file(cached.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
			if (file.InitCheck() == B_OK)
				reply.Flatten(&file);
		}
		ReadRelease(reply, release);
	}
	return status;
}


static BString
Escaped(const BString& text)
{
	BString clean(PlainPunctuation(text));
	BString out;
	for (const char* c = clean.String(); *c != '\0'; c++) {
		unsigned char ch = *c;
		if (strchr("+&|!(){}[]^\"~*?:\\/", ch) != NULL)
			out << ' ';
		else if (isalnum(ch) || ch >= 0x80 || ch == ' ' || ch == '\'' || ch == '-')
			out << (char)ch;
	}
	return out;
}


static BString
UrlEncoded(const BString& text)
{
	BString out;
	for (const char* c = text.String(); *c != '\0'; c++) {
		unsigned char ch = *c;
		if (isalnum(ch) || ch == '-' || ch == '_' || ch == '.')
			out << (char)ch;
		else {
			char hex[4];
			snprintf(hex, sizeof(hex), "%%%02X", ch);
			out << hex;
		}
	}
	return out;
}


status_t
SearchReleases(const BString& album, const BString& artist, int32 trackCount,
	std::vector<MBRelease>& found)
{
	BString query;
	query << "release:(" << Escaped(album) << ")";
	if (!artist.IsEmpty())
		query << " AND artist:(" << Escaped(artist) << ")";
	if (trackCount > 0)
		query << " AND tracks:" << trackCount;

	BString url("https://musicbrainz.org/ws/2/release?fmt=json&limit=3&query=");
	url << UrlEncoded(query);
	BMessage reply;
	status_t status = Fetch(url, reply);
	if (status != B_OK)
		return status;

	// a search gives scores but no track lists, so each candidate is fetched
	found.clear();
	for (const BMessage& entry : Array(reply, "releases")) {
		MBRelease release;
		release.id = String(entry, "id");
		int32 score = Number(entry, "score");
		if (FetchRelease(release.id, release) != B_OK)
			continue;
		release.score = score;
		found.push_back(release);
	}
	return B_OK;
}
