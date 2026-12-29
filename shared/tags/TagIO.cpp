#include "TagIO.h"

#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <OS.h>
#include <Path.h>

#include <taglib/apefile.h>
#include <taglib/aifffile.h>
#include <taglib/fileref.h>
#include <taglib/flacfile.h>
#include <taglib/id3v2tag.h>
#include <taglib/tfilestream.h>
#include <taglib/textidentificationframe.h>
#include <taglib/tvariant.h>
#include <taglib/mp4file.h>
#include <taglib/mpegfile.h>
#include <taglib/opusfile.h>
#include <taglib/tpropertymap.h>
#include <taglib/vorbisfile.h>
#include <taglib/wavfile.h>

#include <string.h>


bool
IsAudioFile(const char* name)
{
	BString file(name);
	for (const char* extension : { ".mp3", ".m4a", ".mp4", ".flac", ".ogg", ".oga", ".opus",
			".wav", ".aif", ".aiff" }) {
		if (file.IEndsWith(extension))
			return true;
	}
	return false;
}


static BString
Utf8(const TagLib::String& value)
{
	return BString(value.toCString(true));
}


static TagLib::String
Text(const BString& value)
{
	return TagLib::String(value.String(), TagLib::String::UTF8);
}


static BString
DescribeFormat(TagLib::File* file, TagLib::AudioProperties* properties)
{
	if (dynamic_cast<TagLib::MPEG::File*>(file) != NULL)
		return "MP3";
	if (dynamic_cast<TagLib::FLAC::File*>(file) != NULL)
		return "FLAC";
	if (dynamic_cast<TagLib::Ogg::Vorbis::File*>(file) != NULL)
		return "Ogg Vorbis";
	if (dynamic_cast<TagLib::Ogg::Opus::File*>(file) != NULL)
		return "Opus";
	if (dynamic_cast<TagLib::RIFF::WAV::File*>(file) != NULL)
		return "WAV";
	if (dynamic_cast<TagLib::RIFF::AIFF::File*>(file) != NULL)
		return "AIFF";
	if (dynamic_cast<TagLib::MP4::File*>(file) != NULL) {
		TagLib::MP4::Properties* mp4 = dynamic_cast<TagLib::MP4::Properties*>(properties);
		if (mp4 != NULL && mp4->codec() == TagLib::MP4::Properties::ALAC)
			return "M4A (Apple Lossless)";
		return "M4A (AAC)";
	}
	return "Audio";
}


status_t
ReadTags(const char* path, TagInfo& info)
{
	TagLib::FileRef file(path, true, TagLib::AudioProperties::Fast);
	if (file.isNull() || file.file() == NULL || !file.file()->isValid())
		return B_BAD_VALUE;

	TagLib::PropertyMap properties = file.file()->properties();
	for (int i = 0; i < F_COUNT; i++) {
		TagLib::String key(kFields[i].tag);
		if (!properties.contains(key))
			continue;
		BString value = Utf8(properties[key].toString("; "));
		// the first of several ISRCs, and the first date when several are listed
		info.values[i] = Normalize((Field)i, value);
		if (kFields[i].kind == KIND_TEXT)
			info.values[i] = value.Trim();
	}
	// a full date tagged as DATE belongs in release date when nothing else gives it
	if (info.values[F_RELEASEDATE].IsEmpty() && properties.contains("DATE")) {
		BString date = Utf8(properties["DATE"].toString("; "));
		date.Trim();
		if (date.Length() > 4)
			info.values[F_RELEASEDATE] = date;
	}
	if (info.values[F_YEAR].IsEmpty() && properties.contains("ORIGINALDATE"))
		info.values[F_YEAR] = Normalize(F_YEAR, Utf8(properties["ORIGINALDATE"].toString("; ")));

	TagLib::AudioProperties* audio = file.audioProperties();
	info.format = DescribeFormat(file.file(), audio);
	if (audio != NULL) {
		info.lengthMs = audio->lengthInMilliseconds();
		info.bitrate = audio->bitrate();
		info.sampleRate = audio->sampleRate();
		info.channels = audio->channels();
	}
	// text named .mp3 still parses as a file, with no sound in it
	if (audio == NULL || audio->lengthInMilliseconds() == 0)
		return B_BAD_DATA;
	TagLib::MPEG::File* mpeg = dynamic_cast<TagLib::MPEG::File*>(file.file());
	if (mpeg != NULL && mpeg->hasID3v2Tag() && mpeg->ID3v2Tag()->header() != NULL)
		info.id3Version = mpeg->ID3v2Tag()->header()->majorVersion();
	auto replay = [&](const char* name, BString& value) {
		if (properties.contains(name))
			value = Utf8(properties[name].toString("; "));
	};
	replay("REPLAYGAIN_TRACK_GAIN", info.trackGain);
	replay("REPLAYGAIN_TRACK_PEAK", info.trackPeak);
	replay("REPLAYGAIN_ALBUM_GAIN", info.albumGain);
	replay("REPLAYGAIN_ALBUM_PEAK", info.albumPeak);
	info.hasReplayGain = !info.trackGain.IsEmpty() || !info.albumGain.IsEmpty();
	info.hasCover = !file.file()->complexProperties("PICTURE").isEmpty();
	return B_OK;
}


status_t
WriteTags(const char* path, const FieldSet& changes, int32 newVersion,
	const std::vector<std::pair<BString, BString>>* extras, const char* cover)
{
	TagLib::FileRef file(path, false);
	if (file.isNull() || file.file() == NULL || !file.file()->isValid())
		return B_BAD_VALUE;

	TagLib::PropertyMap properties = file.file()->properties();
	bool any = false;
	for (int i = 0; i < F_COUNT; i++) {
		if (changes[i].IsEmpty())
			continue;
		TagLib::String key(kFields[i].tag);
		if (changes[i] == kRemove) {
			properties.erase(key);
			any = true;
			continue;
		}

		BString replacement(changes[i]);
		if (kFields[i].kind == KIND_NUMBER && properties.contains(key)) {
			BString existing = Utf8(properties[key].toString("; "));
			if (i == F_YEAR && existing.Length() > 4 && SameValue(F_YEAR, existing, replacement))
				continue;	// the tag already holds a full date for that year
			if (i == F_TRACK || i == F_DISC) {
				// keep the total of "3/12"
				int32 slash = existing.FindFirst('/');
				if (slash > 0)
					replacement << existing.String() + slash;
			}
		}
		properties.replace(key, TagLib::StringList(Text(replacement)));
		any = true;
	}
	if (extras != NULL) {
		for (const auto& extra : *extras) {
			properties.replace(TagLib::String(extra.first.String()), TagLib::StringList(Text(extra.second)));
			any = true;
		}
	}
	if (!any && cover == NULL)
		return B_OK;

	file.file()->setProperties(properties);
	// ID3v2.3 has no release time frame, so TagLib would drop the date it was given
	TagLib::MPEG::File* mpegFile = dynamic_cast<TagLib::MPEG::File*>(file.file());
	if (mpegFile != NULL && !changes[F_RELEASEDATE].IsEmpty() && changes[F_RELEASEDATE] != kRemove) {
		TagLib::ID3v2::Tag* id3 = mpegFile->ID3v2Tag(true);
		int existing = id3->header() != NULL ? id3->header()->majorVersion() : newVersion;
		if (existing != 4) {
			TagLib::ID3v2::UserTextIdentificationFrame* frame
				= TagLib::ID3v2::UserTextIdentificationFrame::find(id3, "RELEASEDATE");
			if (frame == NULL) {
				frame = new TagLib::ID3v2::UserTextIdentificationFrame(TagLib::String::UTF8);
				frame->setDescription("RELEASEDATE");
				id3->addFrame(frame);
			}
			frame->setText(Text(changes[F_RELEASEDATE]));
			id3->removeFrames("TDRL");
		}
	}
	if (cover != NULL) {
		TagLib::FileStream image(cover, true);
		TagLib::ByteVector data = image.readBlock(image.length());
		if (data.isEmpty())
			return B_BAD_DATA;
		TagLib::VariantMap picture;
		picture["data"] = data;
		picture["pictureType"] = TagLib::String("Front Cover");
		picture["mimeType"] = TagLib::String(data.startsWith("\x89PNG") ? "image/png" : "image/jpeg");
		file.file()->setComplexProperties("PICTURE", TagLib::List<TagLib::VariantMap>().append(picture));
	}
	bool saved;
	TagLib::MPEG::File* mpeg = dynamic_cast<TagLib::MPEG::File*>(file.file());
	if (mpeg != NULL) {
		TagLib::ID3v2::Tag* tag = mpeg->ID3v2Tag(false);
		int version = tag != NULL && tag->header() != NULL ? tag->header()->majorVersion()
			: newVersion;
		saved = mpeg->save(TagLib::MPEG::File::ID3v2, TagLib::File::StripNone,
			version == 4 ? TagLib::ID3v2::v4 : TagLib::ID3v2::v3, TagLib::File::DoNotDuplicate);
	} else
		saved = file.save();
	return saved ? B_OK : B_IO_ERROR;
}


status_t
ReadCover(const char* path, BString& imagePath)
{
	TagLib::FileRef file(path, false);
	if (file.isNull() || file.file() == NULL)
		return B_BAD_VALUE;
	TagLib::List<TagLib::VariantMap> pictures = file.file()->complexProperties("PICTURE");
	if (pictures.isEmpty())
		return B_ENTRY_NOT_FOUND;
	TagLib::ByteVector data = pictures.front().value("data").toByteVector();
	if (data.isEmpty())
		return B_ENTRY_NOT_FOUND;

	BPath cache;
	status_t status = find_directory(B_USER_CACHE_DIRECTORY, &cache, true);
	if (status != B_OK)
		return status;
	cache.Append("Pantry/embedded");
	create_directory(cache.Path(), 0755);
	imagePath = cache.Path();
	imagePath << "/" << (int32)find_thread(NULL) << "-" << (int32)data.size() << ".img";
	BFile out(imagePath.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (out.InitCheck() != B_OK)
		return out.InitCheck();
	return out.Write(data.data(), data.size()) == (ssize_t)data.size() ? B_OK : B_IO_ERROR;
}
