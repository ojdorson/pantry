#ifndef REPLAY_GAIN_H
#define REPLAY_GAIN_H


#include <String.h>

#include <atomic>
#include <functional>
#include <vector>

#include "Writer.h"


// How loud a track or an album is, as ffmpeg's EBU R128 meter reads it.
struct Loudness {
	double	lufs = 0;		// integrated loudness
	double	peak = 0;		// sample peak, linear
};

// Measures one file, or the files played one after another as a single program.
status_t MeasureLoudness(const std::vector<BString>& paths, Loudness& loudness,
	const std::atomic<bool>* cancel);

// The ReplayGain 2.0 tag texts: gain against -18 LUFS, and the peak.
BString GainText(const Loudness& loudness);
BString PeakText(const Loudness& loudness);

// Measures the files as one album, and writes track and album gain and peak tags into each,
// the careful way. step is called after each file.
status_t AddReplayGain(const std::vector<BString>& paths, const WriteOptions& options,
	const std::atomic<bool>* cancel, const std::function<void()>& step, BString& error);


#endif
