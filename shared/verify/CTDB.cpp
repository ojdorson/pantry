#include "CTDB.h"

#include <File.h>
#include <OS.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "AccurateRip.h"
#include "Process.h"
#include "Suite.h"


// The value of name="..." in an XML element's text, or an empty string.
static BString
Attribute(const std::string& element, const char* name)
{
	std::string key = std::string(" ") + name + "=\"";
	size_t at = element.find(key);
	if (at == std::string::npos)
		return BString();
	at += key.size();
	size_t end = element.find('"', at);
	if (end == std::string::npos)
		return BString();
	return BString(element.substr(at, end - at).c_str());
}


status_t
FetchCTDB(const std::vector<uint32>& offsets, int32 firstTrack, CTDBDisc& disc)
{
	disc = CTDBDisc();
	const int32 count = AccurateRipTrackCount(offsets, firstTrack);
	if (count < 1 || count > 99 || offsets[0] == 0)
		return B_BAD_VALUE;

	// each track's first sector (without the 150 of pregap), then the lead-out
	BString toc;
	for (int32 i = 0; i <= count; i++) {
		const uint32 frame = i == count ? offsets[0] : offsets[firstTrack + i];
		if (i > 0)
			toc << ":";
		toc << (int32)(frame >= 150 ? frame - 150 : 0);
	}
	disc.toc = toc;
	BString url("https://db.cue.tools/lookup2.php?version=3&ctdb=1&fuzzy=1&metadata=none&toc=");
	url << toc;

	std::string body;
	BString code;
	BString agent(SuiteAgent().c_str());
	status_t status = RunProcess({ "curl", "--silent", "--location", "--max-time", "20",
		"--user-agent", agent, "--write-out", "%{stderr}%{http_code}", url },
		[&](const void* data, size_t size) { body.append((const char*)data, size); },
		&code, NULL);
	if (status != B_OK) {
		disc.note.SetToFormat("couldn't ask (%s): %s", strerror(status), url.String());
		return status;
	}
	if (code != "200" && code != "404") {
		disc.note.SetToFormat("the lookup answered %s: %s", code.String(), url.String());
		return B_ERROR;
	}

	// one <entry .../> element per rip; the answer for an unknown disc has none
	size_t at = 0;
	while ((at = body.find("<entry ", at)) != std::string::npos) {
		size_t end = body.find('>', at);
		if (end == std::string::npos)
			break;
		std::string element = body.substr(at, end - at);
		at = end;
		CTDBEntry entry;
		entry.confidence = atoi(Attribute(element, "confidence").String());
		entry.discCRC = (uint32)strtoul(Attribute(element, "crc32").String(), NULL, 16);
		entry.id = Attribute(element, "id");
		entry.toc = Attribute(element, "toc");
		entry.parityURL = Attribute(element, "hasparity");
		entry.npar = atoi(Attribute(element, "npar").String());
		entry.stride = atoi(Attribute(element, "stride").String());
		BString crcs = Attribute(element, "trackcrcs");
		for (const char* p = crcs.String(); *p != '\0';) {
			while (*p == ' ')
				p++;
			if (*p == '\0')
				break;
			char* stop;
			const uint32 value = (uint32)strtoul(p, &stop, 16);
			if (stop == p)
				break;
			entry.trackCRCs.push_back(value);
			p = stop;
		}
		if ((int32)entry.trackCRCs.size() == count)
			disc.entries.push_back(entry);
	}
	disc.found = !disc.entries.empty();
	if (!disc.found)
		disc.note.SetToFormat("this disc isn't in the database: %s", url.String());
	return B_OK;
}


int32
CTDBMatch(const CTDBDisc& disc, int32 track, uint32 crc)
{
	int32 total = -1;
	for (const CTDBEntry& entry : disc.entries) {
		if (track >= 0 && track < (int32)entry.trackCRCs.size() && entry.trackCRCs[track] == crc)
			total = (total < 0 ? 0 : total) + entry.confidence;
	}
	return total;
}


status_t
FetchCTDBParity(const CTDBEntry& entry, std::vector<uint16>& syndromes)
{
	syndromes.clear();
	if (entry.parityURL.IsEmpty() || entry.npar < 1 || entry.stride < 1)
		return B_BAD_VALUE;
	BString url(entry.parityURL);
	if (!url.StartsWith("http"))
		return B_BAD_VALUE;
	const size_t expected = (size_t)entry.npar * entry.stride * 2 * 2;
	std::string body;
	status_t status = B_ERROR;
	for (int attempt = 0; attempt < 3; attempt++) {
		body.clear();
		BString code;
		BString agent(SuiteAgent().c_str());
		status = RunProcess({ "curl", "--silent", "--location", "--max-time", "60",
			"--user-agent", agent, "--write-out", "%{stderr}%{http_code}", url },
			[&](const void* data, size_t size) { body.append((const char*)data, size); },
			&code, NULL);
		if (status == B_OK && code == "200" && body.size() == expected)
			break;
		status = status != B_OK ? status : code != "200" ? B_ERROR : B_BAD_DATA;
		snooze(1000000);
	}
	if (status != B_OK)
		return status;
	syndromes.resize(body.size() / 2);
	memcpy(syndromes.data(), body.data(), body.size());
	return B_OK;
}


bool
SamplesCRCTrimmed(const BString& wav, int64 skipStart, int64 skipEnd, uint32& crc)
{
	BFile file(wav.String(), B_READ_ONLY);
	off_t size;
	if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK || size < 44)
		return false;
	int64 first = 44 + skipStart;
	int64 last = size - skipEnd;
	if (first > last || file.Seek(first, SEEK_SET) != first)
		return false;
	uint32 table[256];
	for (uint32 i = 0; i < 256; i++) {
		uint32 value = i;
		for (int bit = 0; bit < 8; bit++)
			value = value & 1 ? 0xedb88320 ^ (value >> 1) : value >> 1;
		table[i] = value;
	}
	crc = 0xffffffff;
	std::vector<uint8> buffer(256 * 1024);
	int64 left = last - first;
	while (left > 0) {
		ssize_t bytes = file.Read(buffer.data(), (size_t)std::min<int64>(left, buffer.size()));
		if (bytes <= 0)
			return false;
		for (ssize_t i = 0; i < bytes; i++)
			crc = table[(crc ^ buffer[i]) & 0xff] ^ (crc >> 8);
		left -= bytes;
	}
	crc = ~crc;
	return true;
}


// CTDB leaves out the first stride of the first track and the last stride of the last, where
// drives disagree about the audio next to the lead-in and lead-out. So for those two tracks
// the database's CRC is of the samples without them, and the plain CRC can never match.
// The stride is in stereo samples (10 sectors); the last one is the stride plus whatever of
// the disc's length is left over after whole strides.
int32
CTDBMatchTrack(const CTDBDisc& ctdb, int32 number, int32 tracks, const BString& wav,
	uint32 plain)
{
	int32 total = CTDBMatch(ctdb, number, plain);
	const bool first = number == 0;
	const bool last = number == tracks - 1;
	if (!first && !last)
		return total;
	for (const CTDBEntry& entry : ctdb.entries) {
		if (number >= (int32)entry.trackCRCs.size() || entry.stride < 1
				|| entry.trackCRCs[number] == plain)
			continue;
		int64 skipStart = 0;
		int64 skipEnd = 0;
		if (first)
			skipStart = (int64)entry.stride * 4;
		if (last) {
			// the disc's length in sectors is the last number of its table of contents
			int32 colon = entry.toc.FindLast(':');
			int64 sectors = atoll(entry.toc.String() + (colon < 0 ? 0 : colon + 1));
			int64 firstSector = atoll(entry.toc.String());
			int64 samples = (sectors - firstSector) * 588;
			skipEnd = (entry.stride + samples % entry.stride) * 4;
		}
		uint32 crc;
		if (SamplesCRCTrimmed(wav, skipStart, skipEnd, crc) && crc == entry.trackCRCs[number])
			total = (total < 0 ? 0 : total) + entry.confidence;
	}
	return total;
}
