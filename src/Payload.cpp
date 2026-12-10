#include "Payload.h"

#include <String.h>
#include <File.h>

#include <string.h>

#include <vector>


namespace {

const size_t kBlock = 1 << 18;

class Hasher {
public:
	void Add(const uint8* data, size_t size)
	{
		fBytes += size;
		while (size >= 8) {
			uint64 word;
			memcpy(&word, data, 8);
			Mix(word);
			data += 8;
			size -= 8;
		}
		for (; size > 0; size--, data++) {
			// the rest a byte at a time, so the result doesn't depend on how it was read
			fTail |= (uint64)*data << (8 * fTailSize++);
			if (fTailSize == 8) {
				Mix(fTail);
				fTail = 0;
				fTailSize = 0;
			}
		}
	}

	uint64 Result() const
	{
		uint64 hash = fHash;
		if (fTailSize > 0) {
			hash ^= fTail + fTailSize;
			hash *= 0x9e3779b97f4a7c15ULL;
			hash ^= hash >> 29;
		}
		return hash ^ (fBytes * 0xff51afd7ed558ccdULL);
	}

	int64 Bytes() const { return fBytes; }

private:
	void Mix(uint64 word)
	{
		// a whole word added after a partial one would differ from the byte-wise path,
		// so partial words are only ever completed by Add() above
		fHash ^= word;
		fHash *= 0x9e3779b97f4a7c15ULL;
		fHash ^= fHash >> 29;
	}

	uint64	fHash = 0x243f6a8885a308d3ULL;
	uint64	fTail = 0;
	int		fTailSize = 0;
	int64	fBytes = 0;
};


bool
ReadAt(BFile& file, off_t offset, void* buffer, size_t size)
{
	return file.ReadAt(offset, buffer, size) == (ssize_t)size;
}


uint32
BigEndian32(const uint8* p)
{
	return ((uint32)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}


uint32
LittleEndian32(const uint8* p)
{
	return ((uint32)p[3] << 24) | (p[2] << 16) | (p[1] << 8) | p[0];
}


status_t
HashRange(BFile& file, off_t start, off_t end, Hasher& hasher)
{
	std::vector<uint8> buffer(kBlock);
	for (off_t offset = start; offset < end;) {
		size_t size = (size_t)std::min<off_t>(kBlock, end - offset);
		if (!ReadAt(file, offset, buffer.data(), size))
			return B_IO_ERROR;
		hasher.Add(buffer.data(), size);
		offset += size;
	}
	return B_OK;
}


status_t
HashMP3(BFile& file, off_t size, Hasher& hasher)
{
	off_t start = 0;
	uint8 header[10];
	if (size >= 10 && ReadAt(file, 0, header, 10) && memcmp(header, "ID3", 3) == 0) {
		off_t tag = ((header[6] & 0x7f) << 21) | ((header[7] & 0x7f) << 14)
			| ((header[8] & 0x7f) << 7) | (header[9] & 0x7f);
		start = 10 + tag + ((header[5] & 0x10) != 0 ? 10 : 0);
	}
	off_t end = size;
	uint8 tail[3];
	// an ID3v1 tag, then an APE tag in front of it
	if (end - start > 128 && ReadAt(file, end - 128, tail, 3) && memcmp(tail, "TAG", 3) == 0)
		end -= 128;
	uint8 ape[32];
	if (end - start > 32 && ReadAt(file, end - 32, ape, 32) && memcmp(ape, "APETAGEX", 8) == 0) {
		off_t tagSize = LittleEndian32(ape + 12);
		bool hasHeader = (LittleEndian32(ape + 20) & 0x80000000u) != 0;
		end -= tagSize + (hasHeader ? 32 : 0);
	}
	if (start > end)
		return B_BAD_DATA;
	return HashRange(file, start, end, hasher);
}


status_t
HashFLAC(BFile& file, off_t size, Hasher& hasher)
{
	off_t offset = 0;
	uint8 header[10];
	if (ReadAt(file, 0, header, 10) && memcmp(header, "ID3", 3) == 0)
		offset = 10 + (((header[6] & 0x7f) << 21) | ((header[7] & 0x7f) << 14)
			| ((header[8] & 0x7f) << 7) | (header[9] & 0x7f));
	uint8 magic[4];
	if (!ReadAt(file, offset, magic, 4) || memcmp(magic, "fLaC", 4) != 0)
		return B_BAD_DATA;
	offset += 4;
	for (;;) {
		uint8 block[4];
		if (!ReadAt(file, offset, block, 4))
			return B_BAD_DATA;
		offset += 4 + ((block[1] << 16) | (block[2] << 8) | block[3]);
		if ((block[0] & 0x80) != 0)
			break;
	}
	if (offset > size)
		return B_BAD_DATA;
	return HashRange(file, offset, size, hasher);
}


status_t
HashMP4(BFile& file, off_t size, Hasher& hasher)
{
	bool found = false;
	for (off_t offset = 0; offset + 8 <= size;) {
		uint8 atom[16];
		if (!ReadAt(file, offset, atom, 8))
			return B_BAD_DATA;
		uint64 length = BigEndian32(atom);
		off_t header = 8;
		if (length == 1) {
			if (!ReadAt(file, offset + 8, atom + 8, 8))
				return B_BAD_DATA;
			length = ((uint64)BigEndian32(atom + 8) << 32) | BigEndian32(atom + 12);
			header = 16;
		} else if (length == 0)
			length = size - offset;
		if (length < (uint64)header || offset + (off_t)length > size)
			return B_BAD_DATA;
		if (memcmp(atom + 4, "mdat", 4) == 0) {
			found = true;
			status_t status = HashRange(file, offset + header, offset + length, hasher);
			if (status != B_OK)
				return status;
		}
		offset += length;
	}
	return found ? B_OK : B_BAD_DATA;
}


// WAV keeps the sound in "data", AIFF in "SSND"
status_t
HashChunks(BFile& file, off_t size, bool little, const char* wanted, Hasher& hasher)
{
	bool found = false;
	for (off_t offset = 12; offset + 8 <= size;) {
		uint8 chunk[8];
		if (!ReadAt(file, offset, chunk, 8))
			return B_BAD_DATA;
		uint32 length = little ? LittleEndian32(chunk + 4) : BigEndian32(chunk + 4);
		off_t end = std::min<off_t>(size, offset + 8 + length);
		if (memcmp(chunk, wanted, 4) == 0) {
			found = true;
			status_t status = HashRange(file, offset + 8, end, hasher);
			if (status != B_OK)
				return status;
		}
		offset += 8 + length + (length & 1);
	}
	return found ? B_OK : B_BAD_DATA;
}


// Ogg: the sound is every packet after the header packets (3 for Vorbis, 2 for Opus).
// Tags live in the second header, and rewriting them cuts the pages differently, so
// the hash is of the audio packets, however they were laid out in pages.
status_t
HashOgg(BFile& file, off_t size, Hasher& hasher)
{
	int headersWanted = 0;
	int headers = 0;
	std::vector<uint8> packet;
	std::vector<uint8> body;
	for (off_t offset = 0; offset + 27 <= size;) {
		uint8 page[27];
		if (!ReadAt(file, offset, page, 27) || memcmp(page, "OggS", 4) != 0)
			return B_BAD_DATA;
		int segments = page[26];
		uint8 table[255];
		if (!ReadAt(file, offset + 27, table, segments))
			return B_BAD_DATA;
		size_t total = 0;
		for (int i = 0; i < segments; i++)
			total += table[i];
		body.resize(total);
		if (total > 0 && !ReadAt(file, offset + 27 + segments, body.data(), total))
			return B_BAD_DATA;

		size_t at = 0;
		for (int i = 0; i < segments; i++) {
			packet.insert(packet.end(), body.begin() + at, body.begin() + at + table[i]);
			at += table[i];
			if (table[i] == 255)
				continue;
			if (headersWanted == 0) {
				if (packet.size() >= 8 && memcmp(packet.data(), "OpusHead", 8) == 0)
					headersWanted = 2;
				else
					headersWanted = 3;
			}
			if (headers < headersWanted)
				headers++;
			else {
				uint32 length = packet.size();
				hasher.Add((const uint8*)&length, sizeof(length));
				hasher.Add(packet.data(), packet.size());
			}
			packet.clear();
		}
		offset += 27 + segments + total;
	}
	return headers >= headersWanted && headersWanted > 0 ? B_OK : B_BAD_DATA;
}

}	// namespace


status_t
PayloadHash(const char* path, uint64& hash, int64& bytes)
{
	BFile file(path, B_READ_ONLY);
	if (file.InitCheck() != B_OK)
		return file.InitCheck();
	off_t size;
	if (file.GetSize(&size) != B_OK)
		return B_IO_ERROR;

	uint8 magic[12] = {};
	ReadAt(file, 0, magic, 12);
	BString name(path);
	name.ToLower();

	Hasher hasher;
	status_t status;
	if (memcmp(magic, "RIFF", 4) == 0 && memcmp(magic + 8, "WAVE", 4) == 0)
		status = HashChunks(file, size, true, "data", hasher);
	else if (memcmp(magic, "FORM", 4) == 0
		&& (memcmp(magic + 8, "AIFF", 4) == 0 || memcmp(magic + 8, "AIFC", 4) == 0))
		status = HashChunks(file, size, false, "SSND", hasher);
	else if (memcmp(magic, "OggS", 4) == 0)
		status = HashOgg(file, size, hasher);
	else if (memcmp(magic + 4, "ftyp", 4) == 0)
		status = HashMP4(file, size, hasher);
	else if (memcmp(magic, "fLaC", 4) == 0
		|| (memcmp(magic, "ID3", 3) == 0 && name.IEndsWith(".flac")))
		status = HashFLAC(file, size, hasher);
	else if (name.IEndsWith(".mp3") || memcmp(magic, "ID3", 3) == 0 || magic[0] == 0xff)
		status = HashMP3(file, size, hasher);
	else
		return B_NOT_SUPPORTED;

	if (status != B_OK)
		return status;
	hash = hasher.Result();
	bytes = hasher.Bytes();
	return B_OK;
}
