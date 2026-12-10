#include "ReplayGain.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Process.h"


status_t
MeasureLoudness(const std::vector<BString>& paths, Loudness& loudness,
	const std::atomic<bool>* cancel)
{
	if (paths.empty())
		return B_BAD_VALUE;
	std::vector<BString> arguments = { "ffmpeg", "-nostdin", "-nostats", "-hide_banner" };
	BString graph;
	if (paths.size() == 1) {
		arguments.insert(arguments.end(), { "-i", paths[0], "-af", "ebur128=peak=true:framelog=quiet",
			"-f", "null", "-" });
	}
	for (size_t i = 0; paths.size() > 1 && i < paths.size(); i++) {
		arguments.push_back("-i");
		arguments.push_back(paths[i]);
		graph << "[" << (int32)i << ":a]aresample=48000,aformat=channel_layouts=stereo[a"
			<< (int32)i << "];";
	}
	if (paths.size() > 1) {
		for (size_t i = 0; i < paths.size(); i++)
			graph << "[a" << (int32)i << "]";
		graph << "concat=n=" << (int32)paths.size() << ":v=0:a=1,ebur128=peak=true:framelog=quiet";
		arguments.insert(arguments.end(), { "-filter_complex", graph, "-f", "null", "-" });
	}

	BString errors;
	status_t status = RunProcess(arguments, [](const void*, size_t) {}, &errors, cancel);
	if (status != B_OK)
		return status;

	// the summary at the end: "I:  -14.0 LUFS" and "Peak:  -0.4 dBFS"
	const char* summary = strstr(errors.String(), "Summary:");
	if (summary == NULL)
		return B_BAD_DATA;
	const char* integrated = strstr(summary, "I:");
	const char* peak = strstr(summary, "Peak:");
	if (integrated == NULL || peak == NULL)
		return B_BAD_DATA;
	loudness.lufs = strtod(integrated + 2, NULL);
	loudness.peak = pow(10.0, strtod(peak + 5, NULL) / 20.0);
	return isfinite(loudness.lufs) ? B_OK : B_BAD_DATA;
}


BString
GainText(const Loudness& loudness)
{
	char text[32];
	snprintf(text, sizeof(text), "%.2f dB", -18.0 - loudness.lufs);
	return BString(text);
}


BString
PeakText(const Loudness& loudness)
{
	char text[32];
	snprintf(text, sizeof(text), "%.6f", loudness.peak);
	return BString(text);
}


status_t
AddReplayGain(const std::vector<BString>& paths, const WriteOptions& options,
	const std::atomic<bool>* cancel, const std::function<void()>& step, BString& error)
{
	Loudness album;
	status_t status = MeasureLoudness(paths, album, cancel);
	if (status != B_OK) {
		error = "the album's loudness couldn't be measured";
		return status;
	}
	std::vector<Loudness> tracks(paths.size());
	for (size_t i = 0; i < paths.size(); i++) {
		status = MeasureLoudness(std::vector<BString>(1, paths[i]), tracks[i], cancel);
		if (status != B_OK) {
			error = BString(paths[i]) << ": the loudness couldn't be measured";
			return status;
		}
		// the files are separate tracks, so the album's peak is the highest of theirs
		if (tracks[i].peak > album.peak || i == 0)
			album.peak = tracks[i].peak;
	}
	for (size_t i = 0; i < paths.size(); i++) {
		WriteJob job;
		job.path = paths[i];
		job.summary = "ReplayGain added";
		job.extras = {
			{ "REPLAYGAIN_TRACK_GAIN", GainText(tracks[i]) },
			{ "REPLAYGAIN_TRACK_PEAK", PeakText(tracks[i]) },
			{ "REPLAYGAIN_ALBUM_GAIN", GainText(album) },
			{ "REPLAYGAIN_ALBUM_PEAK", PeakText(album) }
		};
		status = ApplyJob(job, options, error);
		if (status != B_OK)
			return status;
		step();
	}
	return B_OK;
}
