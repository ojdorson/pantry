#ifndef COMPARE_H
#define COMPARE_H


#include <vector>

#include "FieldPane.h"
#include "Matcher.h"


// The fields shared by the whole album, and what a release would make them.
void AlbumRows(const Album& album, const Proposal* proposal, std::vector<FieldRow>& rows);
// Every field a track has, in its tags and in its attributes, beside the proposal.
void TrackRows(const Track& track, const FieldSet* proposed, std::vector<FieldRow>& rows);


#endif
