#include "Reverify.h"

#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <Node.h>
#include <Path.h>

#include <inttypes.h>
#include <stdlib.h>
#include <zlib.h>

#include <algorithm>
#include <map>

#include "AccurateRip.h"
#include "CTDB.h"
#include "Payload.h"
#include "Process.h"


static const int32 kSectorSamples = 588;
static const int32 kWavHeader = 44;


static bool
IsLossless(const BString& format)
{
	return format == "FLAC" || format == "WAV" || format == "AIFF" || format == "M4A (Apple Lossless)";
}


static int32
TrackNumber(const Track& track)
{
	return atoi(track.tags.values[F_TRACK].String());
}


bool
CanVerify(const Album& album, BString& why)
{
	std::map<int32, int> numbers;
	for (const Track& track : album.tracks) {
		if (!track.readable) {
			why = "A file can't be read";
			return false;
		}
		if (!IsLossless(track.tags.format)) {
			why = "Not lossless";
			return false;
		}
		if (track.tags.sampleRate != 44100 || track.tags.channels != 2) {
			why = "Not CD format";
			return false;
		}
		int32 disc = atoi(track.tags.values[F_DISC].String());
		if (disc > 1 || album.discFolders) {
			why = "More than one disc in the folder";
			return false;
		}
		int32 number = TrackNumber(track);
		if (number < 1) {
			why = "A track has no number";
			return false;
		}
		numbers[number]++;
	}
	if (numbers.empty()) {
		why = "No tracks";
		return false;
	}
	int32 expected = 1;
	for (const auto& entry : numbers) {
		if (entry.first != expected++ || entry.second != 1) {
			why = "Tracks are missing or repeated";
			return false;
		}
	}
	return true;
}


void
TocFromFrames(const std::vector<int32>& frames, std::vector<uint32>& offsets, uint32& cddbID)
{
	// as Disc keeps them: the lead-out first, then each track's start, 150 sectors of pregap in
	offsets.assign(frames.size() + 1, 0);
	uint32 at = 150;
	uint32 sum = 0;
	for (size_t i = 0; i < frames.size(); i++) {
		offsets[i + 1] = at;
		for (uint32 seconds = at / 75; seconds > 0; seconds /= 10)
			sum += seconds % 10;
		at += frames[i];
	}
	offsets[0] = at;
	cddbID = (sum % 255) << 24 | (offsets[0] / 75 - offsets[1] / 75) << 8
		| (uint32)frames.size();
}


// The CRC-32 of the samples of a decoded track, as the database makes it.
static bool
SamplesCRC(const BString& wav, uint32& crc)
{
	BFile file(wav.String(), B_READ_ONLY);
	if (file.InitCheck() != B_OK)
		return false;
	file.Seek(kWavHeader, SEEK_SET);
	std::vector<uint8> buffer(1 << 20);
	uLong sum = crc32(0, Z_NULL, 0);
	ssize_t got;
	while ((got = file.Read(buffer.data(), buffer.size())) > 0)
		sum = crc32(sum, buffer.data(), (uInt)got);
	crc = (uint32)sum;
	return got >= 0;
}


VerifyResult
VerifyAlbum(const Album& album, const std::atomic<bool>* cancel)
{
	VerifyResult result;
	if (!CanVerify(album, result.note))
		return result;

	std::vector<const Track*> ordered;
	for (const Track& track : album.tracks)
		ordered.push_back(&track);
	std::sort(ordered.begin(), ordered.end(), [](const Track* a, const Track* b) {
		return TrackNumber(*a) < TrackNumber(*b);
	});

	// a WAV file carries no checksum of its own; CD Masher keeps one of the audio in an
	// attribute, so a change since the rip shows even if the disc isn't in the databases
	BString changed;
	for (const Track* track : ordered) {
		if (track->tags.format != "WAV")
			continue;
		BNode node(track->path.String());
		BString stored;
		if (node.ReadAttrString("Rip:AudioHash", &stored) != B_OK || stored.IsEmpty())
			continue;
		uint64 hash = 0;
		int64 bytes = 0;
		BString now;
		if (PayloadHash(track->path.String(), hash, bytes) == B_OK)
			now.SetToFormat("%016" B_PRIx64, hash);
		if (now != stored) {
			if (!changed.IsEmpty())
				changed << ", ";
			changed << TrackNumber(*track);
		}
	}

	BPath temp;
	find_directory(B_SYSTEM_TEMP_DIRECTORY, &temp);
	BString folder;
	folder.SetToFormat("%s/pantry-verify-%d", temp.Path(), (int)find_thread(NULL));
	create_directory(folder.String(), 0755);

	std::vector<int32> frames;
	std::vector<BString> wavs;
	bool failed = false;
	for (size_t i = 0; i < ordered.size() && !failed; i++) {
		BString wav;
		wav.SetToFormat("%s/%d.wav", folder.String(), (int)i + 1);
		BString errors;
		status_t status = RunProcess({ "ffmpeg", "-nostdin", "-nostats", "-hide_banner", "-y",
			"-i", ordered[i]->path, "-vn", "-map_metadata", "-1", "-fflags", "+bitexact",
			"-flags:a", "+bitexact", "-acodec", "pcm_s16le", "-ar", "44100", "-ac", "2", "-f",
			"wav", wav }, [](const void*, size_t) {}, &errors, cancel);
		off_t size = 0;
		BFile file(wav.String(), B_READ_ONLY);
		if (status != B_OK || file.GetSize(&size) != B_OK || size <= kWavHeader) {
			failed = true;
			result.note = cancel != NULL && *cancel ? "Stopped" : "A file couldn't be decoded";
			break;
		}
		int64 samples = (size - kWavHeader) / 4;
		if ((size - kWavHeader) % 4 != 0 || samples % kSectorSamples != 0) {
			failed = true;
			result.note = "Not whole sectors, so not a straight CD rip";
			result.state = VERIFY_NOT_CHECKED;
			break;
		}
		frames.push_back((int32)(samples / kSectorSamples));
		wavs.push_back(wav);
	}

	if (!failed) {
		std::vector<uint32> offsets;
		uint32 cddbID;
		TocFromFrames(frames, offsets, cddbID);

		ARDisc ar;
		status_t arStatus = FetchAccurateRip(offsets, 1, cddbID, ar);
		CTDBDisc ctdb;
		status_t ctdbStatus = FetchCTDB(offsets, 1, ctdb);
		if (arStatus != B_OK && ctdbStatus != B_OK) {
			result.state = VERIFY_FAILED;
			result.note = "The lookup failed";
		} else {
			result.accurateRipKnown = arStatus == B_OK && ar.found;
			result.ctdbKnown = ctdbStatus == B_OK && ctdb.found;
			const int32 count = (int32)wavs.size();
			for (int32 i = 0; i < count; i++) {
				VerifiedTrack track;
				track.path = ordered[i]->path;
				track.checked = true;
				if (result.accurateRipKnown) {
					uint32 v1, v2;
					if (AccurateRipChecksums(wavs[i], i == 0, i == count - 1, v1, v2)) {
						int32 version;
						track.accurateRip = AccurateRipMatch(ar, i, v1, v2, version);
					}
				}
				if (result.ctdbKnown) {
					uint32 crc;
					if (SamplesCRC(wavs[i], crc))
						track.ctdb = CTDBMatchTrack(ctdb, i, count, wavs[i], crc);
				}
				result.accurateRipMatches += track.accurateRip >= 0;
				result.ctdbMatches += track.ctdb >= 0;
				result.tracks.push_back(track);
			}
			if (!result.accurateRipKnown && !result.ctdbKnown) {
				result.state = VERIFY_UNKNOWN;
				result.note = "Neither database knows this disc";
			} else {
				int32 verified = 0;
				for (const VerifiedTrack& track : result.tracks)
					verified += track.accurateRip >= 0 || track.ctdb >= 0;
				result.state = verified == count ? VERIFY_ALL
					: verified > 0 ? VERIFY_SOME : VERIFY_NONE;
			}
		}
	} else if (result.state != VERIFY_NOT_CHECKED)
		result.state = VERIFY_FAILED;

	for (const BString& wav : wavs)
		BEntry(wav.String()).Remove();
	BEntry(folder.String()).Remove();
	if (!changed.IsEmpty()) {
		if (!result.note.IsEmpty())
			result.note << ". ";
		result.note << "The audio of track " << changed
			<< " is not what CD Masher saved (its stored checksum no longer matches)";
	}
	return result;
}


void
RecordVerification(const VerifyResult& result)
{
	for (const VerifiedTrack& track : result.tracks) {
		if (track.accurateRip < 0 && track.ctdb < 0)
			continue;
		BNode node(track.path.String());
		if (node.InitCheck() != B_OK)
			continue;
		auto text = [&](const char* name, const char* value) {
			BString string(value);
			node.WriteAttrString(name, &string);
		};
		text("Rip:Check", "Verified later");
		if (track.accurateRip >= 0) {
			text("Rip:AccurateRip", "Verified");
			node.WriteAttr("Rip:AccurateRipConfidence", B_INT32_TYPE, 0, &track.accurateRip,
				sizeof(int32));
		}
		if (track.ctdb >= 0) {
			text("Rip:CTDB", "Verified");
			node.WriteAttr("Rip:CTDBConfidence", B_INT32_TYPE, 0, &track.ctdb, sizeof(int32));
		}
	}
}
