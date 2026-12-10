#include "Cover.h"

#include <Bitmap.h>
#include <Directory.h>
#include <File.h>
#include <Entry.h>
#include <FindDirectory.h>
#include <Message.h>
#include <OS.h>
#include <Path.h>
#include <TranslationUtils.h>

#include <private/shared/Json.h>

#include <stdio.h>
#include <strings.h>

#include <algorithm>
#include <functional>
#include <string>

#include "Process.h"
#include "Version.h"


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


status_t
ListCovers(const BString& releaseID, std::vector<CoverImage>& images)
{
	BString url("https://coverartarchive.org/release/");
	url << releaseID;
	BString body, code;
	status_t status = RunProcess({ "curl", "--silent", "--location", "--max-time", "30",
		"--user-agent", PANTRY_AGENT, "--write-out", "%{stderr}%{http_code}", url },
		[&](const void* data, size_t size) { body.Append((const char*)data, size); }, &code,
		NULL);
	if (status != B_OK)
		return status;
	if (code == "404")
		return B_ENTRY_NOT_FOUND;
	if (code != "200")
		return B_IO_ERROR;
	BMessage reply;
	status = BPrivate::BJson::Parse(body, reply);
	if (status != B_OK)
		return status;

	BMessage list = Object(reply, "images");
	for (int32 i = 0;; i++) {
		BString key;
		key << i;
		BMessage item;
		if (list.FindMessage(key.String(), &item) != B_OK)
			break;
		CoverImage image;
		image.kind = String(Object(item, "types"), "0");
		if (image.kind.IsEmpty())
			image.kind = "Other";
		image.original = String(item, "image");
		BMessage thumbnails = Object(item, "thumbnails");
		image.large = String(thumbnails, "1200");
		image.medium = String(thumbnails, "500");
		image.small = String(thumbnails, "250");
		if (image.medium.IsEmpty())
			image.medium = String(thumbnails, "large");
		if (image.small.IsEmpty())
			image.small = String(thumbnails, "small");
		images.push_back(image);
	}
	return images.empty() ? B_ENTRY_NOT_FOUND : B_OK;
}


status_t
CachedDownload(const BString& url, BString& path)
{
	if (url.IsEmpty())
		return B_BAD_VALUE;
	BPath cache;
	status_t status = find_directory(B_USER_CACHE_DIRECTORY, &cache, true);
	if (status != B_OK)
		return status;
	cache.Append("Pantry/covers");
	create_directory(cache.Path(), 0755);

	uint32 hash = 2166136261u;
	for (const char* c = url.String(); *c != '\0'; c++) {
		hash ^= (uint8)*c;
		hash *= 16777619u;
	}
	char name[24];
	snprintf(name, sizeof(name), "/%08x.img", (unsigned)hash);
	path = cache.Path();
	path << name;
	if (BEntry(path.String()).Exists())
		return B_OK;

	BString partial(path);
	partial << "." << find_thread(NULL) << ".part";
	BString code;
	status = RunProcess({ "curl", "--silent", "--location", "--max-time", "120", "--user-agent",
		PANTRY_AGENT, "--output", partial, "--write-out", "%{stderr}%{http_code}", url },
		[](const void*, size_t) {}, &code, NULL);
	if (status == B_OK && code != "200")
		status = code == "404" ? B_ENTRY_NOT_FOUND : B_IO_ERROR;
	if (status == B_OK)
		status = BEntry(partial.String()).Rename(path.String(), true);
	if (status != B_OK)
		BEntry(partial.String()).Remove();
	return status;
}


// FLAC holds a picture up to 16 MB; the others are no smaller in practice.
static const off_t kLargestPicture = 16 * 1024 * 1024;
static const int32 kLargestEdge = 3000;


static bool
IsJpegOrPng(const BString& path)
{
	uint8 magic[4] = {};
	BFile(path.String(), B_READ_ONLY).Read(magic, sizeof(magic));
	return (magic[0] == 0xff && magic[1] == 0xd8) || memcmp(magic, "\x89PNG", 4) == 0;
}


status_t
PrepareCover(const BString& source, int32 edge, BString& path)
{
	off_t size = 0;
	if (BEntry(source.String()).GetSize(&size) != B_OK)
		return B_ENTRY_NOT_FOUND;
	bool fits = true;
	if (edge > 0) {
		BBitmap* bitmap = BTranslationUtils::GetBitmap(source.String());
		fits = bitmap != NULL && bitmap->Bounds().IntegerWidth() < edge
			&& bitmap->Bounds().IntegerHeight() < edge;
		delete bitmap;
	}
	if (fits && size <= kLargestPicture && IsJpegOrPng(source)) {
		path = source;
		return B_OK;
	}

	BPath cache;
	if (find_directory(B_USER_CACHE_DIRECTORY, &cache) != B_OK)
		return B_ERROR;
	cache.Append("Pantry/covers");
	create_directory(cache.Path(), 0755);
	BString name;
	name.SetToFormat("%s/scaled-%zx-%d.jpg", cache.Path(), std::hash<std::string>()(
		std::string(source.String())), (int)edge);
	if (edge <= 0)
		edge = kLargestEdge;
	BString scale;
	scale.SetToFormat("scale='min(%d,iw)':'min(%d,ih)':force_original_aspect_ratio=decrease",
		(int)edge, (int)edge);
	status_t status = RunProcess({ "ffmpeg", "-nostdin", "-v", "error", "-y", "-i", source,
		"-vf", scale, "-frames:v", "1", "-pix_fmt", "yuvj420p", "-q:v", "2", name }, NULL,
		NULL, NULL);
	if (status != B_OK)
		return status;
	path = name;
	return B_OK;
}


void
FolderImages(const BString& folder, std::vector<BString>& paths)
{
	static const char* const kExtensions[] = { ".jpg", ".jpeg", ".png", ".gif", ".bmp", ".webp",
		".tif", ".tiff" };
	BDirectory directory(folder.String());
	BEntry entry;
	std::vector<BString> found;
	while (directory.GetNextEntry(&entry, true) == B_OK) {
		char name[B_FILE_NAME_LENGTH];
		if (!entry.IsFile() || entry.GetName(name) != B_OK)
			continue;
		for (const char* extension : kExtensions) {
			size_t length = strlen(name), tail = strlen(extension);
			if (length > tail && strcasecmp(name + length - tail, extension) == 0) {
				BPath path;
				entry.GetPath(&path);
				found.push_back(path.Path());
				break;
			}
		}
	}
	auto usual = [](const BString& path) {
		BString leaf(BPath(path.String()).Leaf());
		return leaf.IFindFirst("cover") >= 0 || leaf.IFindFirst("folder") >= 0
			|| leaf.IFindFirst("front") >= 0;
	};
	std::sort(found.begin(), found.end(), [&](const BString& a, const BString& b) {
		if (usual(a) != usual(b))
			return usual(a);
		return strcasecmp(a.String(), b.String()) < 0;
	});
	paths.insert(paths.end(), found.begin(), found.end());
}
