#include "Discogs.h"

#include <Message.h>
#include <OS.h>

#include <private/shared/Json.h>

#include <stdlib.h>
#include <string.h>

#include "Process.h"
#include "Suite.h"


// Discogs allows 60 requests a minute with a token
static const bigtime_t kDiscogsGap = 1100000;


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


static std::vector<BString>
Strings(const BMessage& message, const char* name)
{
	std::vector<BString> items;
	BMessage array = Object(message, name);
	for (int32 i = 0;; i++) {
		BString key, value;
		key << i;
		if (array.FindString(key.String(), &value) != B_OK)
			break;
		items.push_back(value);
	}
	return items;
}


// Discogs tells people apart by adding " (2)" to a name
static BString
PlainName(BString name)
{
	int32 open = name.FindLast(" (");
	if (open > 0 && name.EndsWith(")")) {
		bool digits = true;
		for (int32 i = open + 2; i < name.Length() - 1; i++)
			digits = digits && name[i] >= '0' && name[i] <= '9';
		if (digits)
			name.Truncate(open);
	}
	return name;
}


static BString
Names(const BMessage& message, const char* name)
{
	BString joined;
	for (const BMessage& artist : Array(message, name)) {
		BString one = PlainName(String(artist, "name"));
		if (one.IsEmpty())
			continue;
		BString join = String(artist, "join");
		if (!joined.IsEmpty() && joined[joined.Length() - 1] != ' ')
			joined << " ";
		joined << one;
		if (!join.IsEmpty() && join != ",")
			joined << " " << join;
		else if (join == ",")
			joined << ",";
	}
	joined.Trim();
	if (joined.EndsWith(","))
		joined.Truncate(joined.Length() - 1);
	return joined;
}


int32
DiscogsDuration(const BString& text)
{
	int32 colon = text.FindLast(':');
	if (colon <= 0)
		return 0;
	int32 seconds = atoi(text.String() + colon + 1);
	int32 minutes = atoi(text.String());
	return (minutes * 60 + seconds) * 1000;
}


static BString
Composers(const BMessage& entry)
{
	BString composers;
	for (const BMessage& credit : Array(entry, "extraartists")) {
		BString role = String(credit, "role");
		if (role.IFindFirst("written") < 0 && role.IFindFirst("composed") < 0
				&& role.IFindFirst("music by") < 0)
			continue;
		BString name = PlainName(String(credit, "name"));
		if (name.IsEmpty())
			continue;
		BString wrapped = BString(", ") << composers << ", ";
		if (wrapped.FindFirst(BString(", ") << name << ", ") >= 0)
			continue;
		if (!composers.IsEmpty())
			composers << ", ";
		composers << name;
	}
	return composers;
}


status_t
DiscogsParseRelease(const BString& json, MBRelease& release)
{
	BMessage reply;
	if (BPrivate::BJson::Parse(json, reply) != B_OK || String(reply, "title").IsEmpty())
		return B_BAD_DATA;
	release = MBRelease();
	release.source = "Discogs";
	double id = 0;
	reply.FindDouble("id", &id);
	release.id << (int64)id;
	double master = 0;
	if (reply.FindDouble("master_id", &master) == B_OK && master > 0)
		release.masterID << (int64)master;
	release.title = String(reply, "title");
	release.artist = Names(reply, "artists");
	release.country = String(reply, "country");
	release.date = String(reply, "released");
	double year = 0;
	reply.FindDouble("year", &year);
	if (release.date.IsEmpty() && year > 0)
		release.date << (int32)year;
	release.originalDate = release.date;
	release.status = "Official";
	for (const BMessage& label : Array(reply, "labels")) {
		release.label = PlainName(String(label, "name"));
		break;
	}
	// the genre people would put in a tag: Discogs's broad genres, in its own order
	for (const BString& genre : Strings(reply, "genres")) {
		if (!release.genre.IsEmpty())
			release.genre << "; ";
		release.genre << genre;
	}

	BString releaseComposers = Composers(reply);
	int32 position = 0;
	int32 discs = 1;
	for (const BMessage& entry : Array(reply, "tracklist")) {
		BString type = String(entry, "type_");
		if (!type.IsEmpty() && type != "track")
			continue;
		MBTrack track;
		BString where = String(entry, "position");
		// "1-3" is disc one, track three; "3" is track three; "A1" is a side of a record
		int32 dash = where.FindFirst('-');
		position++;
		track.disc = 1;
		track.position = position;
		if (dash > 0 && where[0] >= '0' && where[0] <= '9') {
			track.disc = atoi(where.String());
			track.position = atoi(where.String() + dash + 1);
		} else if (where.Length() > 0 && where[0] >= '0' && where[0] <= '9') {
			track.position = atoi(where.String());
		}
		if (track.disc > discs)
			discs = track.disc;
		track.title = String(entry, "title");
		track.artist = Names(entry, "artists");
		if (track.artist.IsEmpty())
			track.artist = release.artist;
		track.lengthMs = DiscogsDuration(String(entry, "duration"));
		track.composer = Composers(entry);
		if (track.composer.IsEmpty())
			track.composer = releaseComposers;
		release.tracks.push_back(track);
	}
	release.discCount = discs;
	return release.tracks.empty() ? B_BAD_DATA : B_OK;
}


static status_t
Fetch(const BString& url, BString& body)
{
	std::string token = DiscogsToken();
	if (token.empty())
		return B_NOT_ALLOWED;
	static bigtime_t sNext = 0;
	bigtime_t now = system_time();
	if (now < sNext)
		snooze(sNext - now);
	sNext = system_time() + kDiscogsGap;

	BString header("Authorization: Discogs token=");
	header << token.c_str();
	BString agent(SuiteAgent().c_str());
	for (int attempt = 0; attempt < 4; attempt++) {
		BString code;
		body = "";
		status_t status = RunProcess({ "curl", "--silent", "--location", "--max-time", "30",
			"--user-agent", agent, "--header", header, "--write-out", "%{stderr}%{http_code}",
			url }, [&](const void* data, size_t size) { body.Append((const char*)data, size); },
			&code, NULL);
		if (status == B_OK && code == "200")
			return B_OK;
		if (code == "404")
			return B_ENTRY_NOT_FOUND;
		if (code == "401")
			return B_NOT_ALLOWED;
		if (code != "429" && code != "503")
			return B_IO_ERROR;
		snooze((attempt + 1) * 5000000LL);
	}
	return B_BUSY;
}


static BString
Escaped(const BString& text)
{
	BString out;
	for (const char* c = text.String(); *c != '\0'; c++) {
		unsigned char ch = *c;
		if ((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')
				|| ch == '-' || ch == '.' || ch == '_' || ch == '~')
			out << (char)ch;
		else {
			char buffer[8];
			snprintf(buffer, sizeof(buffer), "%%%02X", ch);
			out << buffer;
		}
	}
	return out;
}


status_t
DiscogsFetch(const BString& id, MBRelease& release)
{
	BString url("https://api.discogs.com/releases/");
	url << id;
	BString body;
	status_t status = Fetch(url, body);
	if (status != B_OK)
		return status;
	return DiscogsParseRelease(body, release);
}


status_t
DiscogsSearch(const BString& album, const BString& artist, int32 trackCount,
	std::vector<MBRelease>& found)
{
	found.clear();
	BString url("https://api.discogs.com/database/search?type=release&per_page=8&release_title=");
	url << Escaped(album) << "&artist=" << Escaped(artist);
	BString body;
	status_t status = Fetch(url, body);
	if (status != B_OK)
		return status;
	BMessage reply;
	if (BPrivate::BJson::Parse(body, reply) != B_OK)
		return B_BAD_DATA;
	int32 looked = 0;
	for (const BMessage& hit : Array(reply, "results")) {
		double id = 0;
		hit.FindDouble("id", &id);
		if (id <= 0 || looked >= 5)
			continue;
		looked++;
		BString text;
		text << (int64)id;
		MBRelease release;
		if (DiscogsFetch(text, release) != B_OK)
			continue;
		// a different number of tracks is a different edition: fewer worth keeping
		if (trackCount > 0 && (int32)release.tracks.size() != trackCount && looked > 2)
			continue;
		found.push_back(release);
	}
	return found.empty() ? B_ENTRY_NOT_FOUND : B_OK;
}
