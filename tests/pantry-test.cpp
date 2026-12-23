// Command line driver for the core, used by run-tests.sh.
#include <Node.h>
#include <OS.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Autolock.h>
#include <File.h>
#include <Locker.h>
#include <atomic>
#include <map>

#include "Attributes.h"
#include "History.h"
#include "Indexes.h"
#include "Layout.h"
#include "ReplayGain.h"
#include "Library.h"
#include "Matcher.h"
#include "MusicBrainz.h"
#include "Organize.h"
#include "Combine.h"
#include "Discogs.h"
#include "GapFill.h"
#include "Reverify.h"
#include "Suite.h"
#include "Settings.h"
#include "Payload.h"
#include "Playlist.h"
#include "TagIO.h"
#include "Writer.h"


static void
PrintValues(const FieldSet& values)
{
	for (int i = 0; i < F_COUNT; i++) {
		if (!values[i].IsEmpty())
			printf("  %s=%s\n", kFields[i].label, values[i].String());
	}
}


static int
Read(const char* path)
{
	TagInfo tags;
	if (ReadTags(path, tags) != B_OK) {
		printf("unreadable\n");
		return 1;
	}
	printf("format=%s id3=%d length=%d rate=%d channels=%d cover=%d replaygain=%d\n", tags.format.String(),
		(int)tags.id3Version, (int)tags.lengthMs, (int)tags.sampleRate, (int)tags.channels,
		(int)tags.hasCover, (int)tags.hasReplayGain);
	printf("tags:\n");
	PrintValues(tags.values);
	BNode node(path);
	AttributeState attributes;
	ReadAttributes(node, attributes);
	printf("attributes:\n");
	PrintValues(attributes.values);
	printf("status=%s confidence=%d synced=%s\n", attributes.status.String(),
		(int)attributes.confidence, attributes.synced.String());
	return 0;
}


// write <file> <what> key=value ...  where what is tags, attributes or both
static int
Write(int argc, char** argv)
{
	WriteJob job;
	job.path = argv[2];
	BString what(argv[3]);
	for (int i = 4; i < argc; i++) {
		BString pair(argv[i]);
		int32 equals = pair.FindFirst('=');
		BString key, value;
		pair.CopyInto(key, 0, equals);
		pair.CopyInto(value, equals + 1, pair.Length());
		if (value == "-")
			value = kRemove;
		for (int f = 0; f < F_COUNT; f++) {
			if (key == kFields[f].label) {
				if (what != "attributes")
					job.tags[f] = value;
				if (what != "tags")
					job.attributes[f] = value;
			}
		}
	}
	job.summary = "test";
	job.setState = true;
	job.status = "Test";
	job.confidence = 90;
	WriteOptions options;
	options.id3Version = getenv("ID3V") != NULL ? atoi(getenv("ID3V")) : 3;
	BString error;
	status_t status = ApplyJob(job, options, error);
	printf("write: %s %s\n", strerror(status), error.String());
	return status == B_OK ? 0 : 1;
}


static int
Undo(const char* path)
{
	std::vector<HistoryEntry> entries;
	ListHistory(entries);
	for (const HistoryEntry& entry : entries) {
		if (entry.path == path && !entry.undone) {
			BString error;
			WriteOptions options;
			status_t status = UndoEntry(entry, options, error);
			printf("undo: %s %s\n", strerror(status), error.String());
			return status == B_OK ? 0 : 1;
		}
	}
	printf("undo: no entry\n");
	return 1;
}


static int
Scan(const char* folder, int threads)
{
	std::atomic<bool> cancel(false);
	ScanReport report = ScanFolder(folder, cancel, threads, [](AlbumPointer album) {
		printf("album '%s' by '%s' folder=%s tracks=%d unreadable=%d noattr=%d differing=%d "
			"discfolders=%d\n", album->name.String(), album->artist.String(),
			album->folder.String(), (int)album->tracks.size(), (int)album->unreadable,
			(int)album->missingAttributes, (int)album->differing, (int)album->discFolders);
	});
	printf("files=%d albums=%d list=%.0fms read=%.0fms\n", (int)report.files,
		(int)report.albums, report.listTime / 1000.0, report.readTime / 1000.0);
	return 0;
}


static int
Match(const char* folder)
{
	std::atomic<bool> cancel(false);
	ScanFolder(folder, cancel, 4, [](AlbumPointer album) {
		std::vector<Proposal> all;
		status_t status = FindReleases(*album, all);
		printf("album '%s': %s, %d candidates\n", album->name.String(), strerror(status),
			(int)all.size());
		if (status != B_OK)
			return;
		Proposal& proposal = all[0];
		printf("  release %s '%s' by '%s' %s tracks=%d\n", proposal.release.id.String(),
			proposal.release.title.String(), proposal.release.artist.String(),
			proposal.release.date.String(), (int)proposal.release.tracks.size());
		printf("  confidence %d (%s) unmatched=%d reason=%s\n", (int)proposal.confidence,
			ConfidenceWord(proposal.confidence), (int)proposal.unmatched,
			proposal.reason.String());
		PrintValues(proposal.values[0]);
		for (size_t i = 0; i < album->tracks.size(); i++) {
			printf(" %s -> %s\n", album->tracks[i].name.String(),
				proposal.match[i] < 0 ? "(none)"
					: proposal.release.tracks[proposal.match[i]].title.String());
		}
	});
	return 0;
}


// compare <folder>: what the release the files name would change in files CD Masher wrote.
// Anything listed is a disagreement between Pantry and CD Masher.
static int
Compare(const char* folder)
{
	std::atomic<bool> cancel(false);
	int mismatches = 0, tracks = 0, albums = 0;
	ScanFolder(folder, cancel, 4, [&](AlbumPointer album) {
		std::map<BString, int> named;
		for (const Track& track : album->tracks)
			named[track.tags.values[F_MB_RELEASE]]++;
		BString id;
		int best = 0;
		for (const auto& entry : named) {
			if (!entry.first.IsEmpty() && entry.second > best) {
				id = entry.first;
				best = entry.second;
			}
		}
		if (id.IsEmpty())
			return;
		MBRelease release;
		if (FetchRelease(id, release) != B_OK) {
			printf("%s: couldn't fetch %s\n", album->name.String(), id.String());
			return;
		}
		Proposal proposal;
		BuildProposal(*album, release, proposal);
		albums++;
		for (size_t i = 0; i < album->tracks.size(); i++) {
			const Track& track = album->tracks[i];
			tracks++;
			if (proposal.match[i] < 0) {
				printf("%s / %s: no match on the release\n", album->name.String(),
					track.name.String());
				mismatches++;
				continue;
			}
			for (int f = 0; f < F_COUNT; f++) {
				const BString& wanted = proposal.values[i][f];
				const BString& have = track.tags.values[f];
				if (wanted.IsEmpty() || have.IsEmpty() || SameValue((Field)f, wanted, have))
					continue;
				printf("%s / %s: %s is '%s', Pantry says '%s'\n", album->name.String(),
					track.name.String(), kFields[f].label, have.String(), wanted.String());
				mismatches++;
			}
		}
	});
	printf("compared %d tracks in %d albums: %d disagreements\n", tracks, albums, mismatches);
	return mismatches == 0 ? 0 : 1;
}


static int
Plan(const char* folder, const char* root)
{
	std::atomic<bool> cancel(false);
	ScanFolder(folder, cancel, 4, [&](AlbumPointer album) {
		std::vector<Move> moves;
		PlanMoves(*album, AlbumRoot(*album, root), "Compilations", moves);
		for (const Move& move : moves)
			printf("%s -> %s%s\n", move.from.String(), move.to.String(),
				move.conflict ? " CONFLICT" : "");
	});
	return 0;
}


int
main(int argc, char** argv)
{
	disable_debugger(1);
	RegisterAttributes();
	setvbuf(stdout, NULL, _IOLBF, 0);
	BString command(argc > 1 ? argv[1] : "");
	if (command == "read" && argc > 2)
		return Read(argv[2]);
	if (command == "write" && argc > 4)
		return Write(argc, argv);
	if (command == "undo" && argc > 2)
		return Undo(argv[2]);
	if (command == "scan" && argc > 2)
		return Scan(argv[2], argc > 3 ? atoi(argv[3]) : 4);
	if (command == "match" && argc > 2)
		return Match(argv[2]);
	if (command == "compare" && argc > 2)
		return Compare(argv[2]);
	if (command == "plan" && argc > 3)
		return Plan(argv[2], argv[3]);
	if (command == "payload" && argc > 2) {
		uint64 hash;
		int64 bytes;
		status_t status = PayloadHash(argv[2], hash, bytes);
		printf("payload %s %llx %lld\n", strerror(status), (unsigned long long)hash,
			(long long)bytes);
		return status == B_OK ? 0 : 1;
	}
	if (command == "setfolder" && argc > 2) {
		Settings settings;
		LoadSettings(settings);
		settings.folders.clear();
		settings.folders.push_back(argv[2]);
		settings.welcomed = argc > 3;
		SaveSettings(settings);
		return 0;
	}
	if (command == "playlist" && argc > 4) {
		MoveMap moves;
		moves[argv[3]] = argv[4];
		std::vector<BString> all = { argv[2] }, affected;
		AffectedPlaylists(all, moves, affected);
		int32 entries = 0;
		BString error;
		status_t status = B_OK;
		if (!affected.empty())
			status = UpdatePlaylist(argv[2], moves, entries, error);
		printf("playlist: affected=%d entries=%d %s %s\n", (int)affected.size(), (int)entries,
			strerror(status), error.String());
		return status == B_OK ? 0 : 1;
	}
	if (command == "cover" && argc > 3) {
		WriteJob job;
		job.path = argv[3];
		job.cover = argv[2];
		job.summary = "cover";
		WriteOptions options;
		BString error;
		status_t status = ApplyJob(job, options, error);
		printf("cover: %s %s\n", strerror(status), error.String());
		return status == B_OK ? 0 : 1;
	}
	if (command == "replaygain" && argc > 2) {
		std::vector<BString> paths;
		for (int i = 2; i < argc; i++)
			paths.push_back(argv[i]);
		WriteOptions options;
		BString error;
		status_t status = AddReplayGain(paths, options, NULL, []() {}, error);
		printf("replaygain: %s %s\n", strerror(status), error.String());
		return status == B_OK ? 0 : 1;
	}
	if (command == "groups" && argc > 2) {
		std::vector<AlbumPointer> all;
		std::atomic<bool> never(false);
		ScanFolder(argv[2], never, 2, [&](AlbumPointer a) { all.push_back(a); });
		std::vector<AlbumPointer> firsts;
		for (auto& a : all) {
			AlbumPointer first;
			for (auto& f : firsts) {
				if (a->IsCopyOf(*f)) {
					first = f;
					break;
				}
			}
			if (first.get() != NULL)
				first->copies.push_back(a);
			else
				firsts.push_back(a);
		}
		for (auto& f : firsts) {
			printf("album %s: %d copies\n", f->name.String(), (int)f->copies.size());
			for (auto& c : f->copies) {
				int32 bad = 0;
				for (size_t i = 0; i < c->tracks.size(); i++)
					bad += CounterpartIndex(*f, *c, i) < 0;
				printf("  %s unmatched=%d\n", c->folder.String(), (int)bad);
			}
		}
		return 0;
	}
	if (command == "layout" && argc > 3) {
		BMessage layout;
		status_t status = ReadLayout(argv[2], layout);
		if (status == B_OK)
			status = ApplyLayout(argv[3], layout);
		printf("layout: %s\n", strerror(status));
		return status == B_OK ? 0 : 1;
	}
	if (command == "recover") {
		for (const BString& line : RecoverJournal())
			printf("%s\n", line.String());
		return 0;
	}
	if (command == "mb" && argc > 2) {
		MBRelease release;
		status_t status = FetchRelease(argv[2], release);
		printf("mb: %s '%s' by '%s' %s tracks=%d\n", strerror(status), release.title.String(),
			release.artist.String(), release.date.String(), (int)release.tracks.size());
		return status == B_OK ? 0 : 1;
	}
	if (command == "verify" && argc > 2) {
		// verify <folder>: AccurateRip and CTDB for each album found, no disc
		std::atomic<bool> cancel(false);
		ScanFolder(argv[2], cancel, 2, [&](AlbumPointer album) {
			BString why;
			if (!CanVerify(*album, why)) {
				printf("album '%s': not checked (%s)\n", album->name.String(), why.String());
				return;
			}
			VerifyResult r = VerifyAlbum(*album, &cancel);
			printf("album '%s': state=%d ar=%d/%d%s ctdb=%d/%d%s %s\n", album->name.String(),
				(int)r.state, (int)r.accurateRipMatches, (int)r.tracks.size(),
				r.accurateRipKnown ? "" : "(unknown)", (int)r.ctdbMatches, (int)r.tracks.size(),
				r.ctdbKnown ? "" : "(unknown)", r.note.String());
		});
		return 0;
	}
	if (command == "fillgaps" && argc > 2) {
		// fillgaps <folder> [write]: what a lookup would fill in; with "write", does it
		std::atomic<bool> cancel(false);
		const bool write = argc > 3 && BString(argv[3]) == "write";
		ScanFolder(argv[2], cancel, 2, [&](AlbumPointer album) {
			std::vector<Proposal> all;
			status_t status = FindReleases(*album, all);
			if (status != B_OK) {
				printf("album '%s': %s\n", album->name.String(), strerror(status));
				return;
			}
			std::vector<WriteJob> jobs;
			GapCounts counts;
			FindGaps(*album, all[0], GenreList::Make(UserGenres()), jobs, counts);
			printf("album '%s': %s %d: composer=%d isrc=%d recording=%d genre=%d skipped=%d jobs=%d\n",
				album->name.String(), ConfidenceWord(all[0].confidence), (int)all[0].confidence,
				(int)counts.composer, (int)counts.isrc, (int)counts.recording, (int)counts.genre,
				(int)counts.skipped, (int)jobs.size());
			if (write && all[0].confidence >= 80) {
				WriteOptions options;
				for (const WriteJob& job : jobs) {
					BString error;
					if (ApplyJob(job, options, error) != B_OK)
						printf("  failed %s: %s\n", job.path.String(), error.String());
				}
			}
		});
		return 0;
	}
	if (command == "discogs" && argc > 2) {
		// discogs <file.json>: a release as Discogs gives it, read the way Pantry reads it
		BFile file(argv[2], B_READ_ONLY);
		off_t size = 0;
		file.GetSize(&size);
		BString json;
		char* buffer = json.LockBuffer(size + 1);
		ssize_t got = file.Read(buffer, size);
		buffer[got < 0 ? 0 : got] = '\0';
		json.UnlockBuffer(got < 0 ? 0 : got);
		MBRelease release;
		status_t status = DiscogsParseRelease(json, release);
		printf("%s '%s' by '%s' %s genre='%s' label='%s' tracks=%d discs=%d\n", strerror(status),
			release.title.String(), release.artist.String(), release.date.String(),
			release.genre.String(), release.label.String(), (int)release.tracks.size(),
			(int)release.discCount);
		for (const MBTrack& track : release.tracks)
			printf("  %d-%d '%s' by '%s' %dms composer='%s'\n", (int)track.disc,
				(int)track.position, track.title.String(), track.artist.String(),
				(int)track.lengthMs, track.composer.String());
		return 0;
	}
	if (command == "discogs-search" && argc > 3) {
		std::vector<MBRelease> found;
		status_t status = DiscogsSearch(argv[2], argv[3], 0, found);
		printf("%s: %d releases\n", strerror(status), (int)found.size());
		for (const MBRelease& release : found)
			printf("  %s '%s' by '%s' %s tracks=%d genre='%s' composer1='%s'\n",
				release.id.String(), release.title.String(), release.artist.String(),
				release.date.String(), (int)release.tracks.size(), release.genre.String(),
				release.tracks.empty() ? "" : release.tracks[0].composer.String());
		return 0;
	}
	if (command == "genres" && argc > 2) {
		// genres <folder>: every spelling of genre, what it would become
		std::atomic<bool> cancel(false);
		std::map<std::string, int> counts;
		BLocker lock;
		ScanFolder(argv[2], cancel, 4, [&](AlbumPointer album) {
			BAutolock locker(lock);
			for (const Track& track : album->tracks)
				counts[track.tags.values[F_GENRE].String()]++;
		});
		GenreList list = GenreList::Make(UserGenres());
		for (const auto& entry : counts) {
			GenreResult result = list.Clean(entry.first);
			printf("%5d  %-34s -> %-34s %s%s\n", entry.second, entry.first.c_str(),
				result.value.c_str(), result.unknown.empty() ? "" : "NEEDS A LOOK",
				!result.unknown.empty() || result.value == entry.first ? "" : " (spelling)");
		}
		return 0;
	}
	if (command == "combine") {
		Album album;
		for (int i = 0; i < 2; i++) {
			Track track;
			track.path << "/x/" << i;
			track.readable = true;
			track.tags.values[F_TITLE] = i == 0 ? "Alpha" : "Beta";
			track.tags.values[F_TRACK] << i + 1;
			track.tags.values[F_ALBUM] = "Disc";
			track.tags.lengthMs = 180000;
			if (i == 1)
				track.tags.values[F_COMPOSER] = "File Composer";
			album.tracks.push_back(track);
		}
		MBRelease mb;
		mb.title = "Disc";
		mb.artist = "Band";
		mb.date = "1999-05-01";
		MBRelease discogs;
		discogs.source = "Discogs";
		discogs.title = "Disc (Remaster)";
		discogs.artist = "Band";
		discogs.genre = "Hip Hop";
		for (int i = 0; i < 2; i++) {
			MBTrack a;
			a.position = i + 1;
			a.title = i == 0 ? "Alpha" : "Beta";
			a.lengthMs = 180000;
			a.isrc = i == 0 ? "AA1" : "";
			a.composer = "";
			mb.tracks.push_back(a);
			MBTrack b = a;
			b.isrc = "";
			b.composer = i == 0 ? "Disc Composer" : "Other";
			discogs.tracks.push_back(b);
		}
		Combination combination;
		GenreList genres = GenreList::Builtin();
		StartCombination(combination, album, { mb, discogs }, genres);
		int32 from0, from1;
		BString composer0 = CombinedValue(combination, 0, F_COMPOSER, genres, &from0);
		BString isrc0 = CombinedValue(combination, 0, F_ISRC, genres, NULL);
		BString genre = CombinedValue(combination, 1, F_GENRE, genres, &from1);
		std::vector<WriteJob> jobs;
		CombinationJobs(combination, genres, jobs);
		printf("composer=%s from=%d isrc=%s genre=%s from=%d album=%d jobs=%d keep=%s\n",
			composer0.String(), (int)from0, isrc0.String(), genre.String(), (int)from1,
			(int)combination.choice[F_ALBUM], (int)jobs.size(),
			jobs.size() > 1 ? jobs[1].tags[F_COMPOSER].String() : "-");
		return 0;
	}
	if (command == "gaps") {
		// an album of three tracks against a release: what would be filled, and what not
		Album album;
		const char* titles[] = { "One", "Two", "Three" };
		for (int i = 0; i < 3; i++) {
			Track track;
			track.path << "/x/" << i;
			track.readable = true;
			track.tags.values[F_TITLE] = titles[i];
			track.tags.values[F_TRACK] << i + 1;
			track.tags.lengthMs = 200000;
			if (i == 0)
				track.tags.values[F_COMPOSER] = "Kept Composer";
			if (i == 1)
				track.tags.values[F_GENRE] = "Misc";
			if (i == 2) {
				track.tags.values[F_GENRE] = "Rock";
				track.tags.values[F_TITLE] = "Three (a different song)";
			}
			album.tracks.push_back(track);
		}
		Proposal proposal;
		proposal.release.id = "rel";
		proposal.release.genre = "hip hop";
		for (int i = 0; i < 3; i++) {
			MBTrack track;
			track.position = i + 1;
			track.title = i == 2 ? "Three" : titles[i];
			track.composer = "New Composer";
			track.isrc = "US0000000";
			track.recordingID = "rec";
			track.lengthMs = i == 2 ? 100000 : 201000;
			proposal.release.tracks.push_back(track);
			proposal.match.push_back(i);
		}
		proposal.confidence = 90;
		std::vector<WriteJob> jobs;
		GapCounts counts;
		FindGaps(album, proposal, GenreList::Builtin(), jobs, counts);
		printf("jobs=%d composer=%d isrc=%d genre=%d skipped=%d keep=%d first=%s misc=%s\n",
			(int)jobs.size(), (int)counts.composer, (int)counts.isrc, (int)counts.genre,
			(int)counts.skipped, (int)jobs[0].tags[F_COMPOSER].IsEmpty(),
			jobs[0].tags[F_ISRC].String(), jobs[1].tags[F_GENRE].String());
		return 0;
	}
	fprintf(stderr, "usage: pantry-test read|write|undo|scan|match|plan|payload|recover|mb\n");
	return 2;
}
