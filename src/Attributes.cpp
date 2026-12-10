#include "Attributes.h"

#include <InterfaceDefs.h>
#include <MimeType.h>
#include <Message.h>
#include <fs_attr.h>

#include <stdlib.h>
#include <string.h>


static bool
ReadText(BNode& node, const char* name, BString& value)
{
	attr_info info;
	if (node.GetAttrInfo(name, &info) != B_OK || info.size <= 0 || info.size > 65536)
		return false;
	char* buffer = value.LockBuffer(info.size + 1);
	if (buffer == NULL)
		return false;
	ssize_t size = node.ReadAttr(name, info.type, 0, buffer, info.size);
	if (size < 0)
		size = 0;
	buffer[size] = '\0';
	value.UnlockBuffer(strlen(buffer));
	return true;
}


static bool
ReadFieldValue(BNode& node, Field field, const char* name, BString& value)
{
	attr_info info;
	if (node.GetAttrInfo(name, &info) != B_OK)
		return false;
	if (kFields[field].kind == KIND_NUMBER && info.type == B_INT32_TYPE) {
		int32 number = 0;
		if (node.ReadAttr(name, B_INT32_TYPE, 0, &number, sizeof(number)) != sizeof(number))
			return false;
		// a year or disc of 0 means nothing; track 0 is real
		if (number < 0 || (number == 0 && field != F_TRACK))
			return false;
		value.SetToFormat("%d", (int)number);
		return true;
	}
	if (!ReadText(node, name, value))
		return false;
	value.Trim();
	if (kFields[field].kind == KIND_NUMBER)
		value = Normalize(field, value);
	return !value.IsEmpty();
}


status_t
ReadAttributes(BNode& node, AttributeState& state)
{
	status_t status = node.InitCheck();
	if (status != B_OK)
		return status;

	for (int i = 0; i < F_COUNT; i++) {
		Field field = (Field)i;
		BString own, twin;
		bool hasOwn = ReadFieldValue(node, field, kFields[i].attribute, own);
		bool hasTwin = kFields[i].twin != NULL
			&& ReadFieldValue(node, field, kFields[i].twin, twin);
		if (hasOwn) {
			state.values[i] = own;
			state.twinDiffers[i] = hasTwin && !SameValue(field, own, twin);
		} else if (hasTwin)
			state.values[i] = twin;
	}
	ReadText(node, "Pantry:Synced", state.synced);
	ReadText(node, "Pantry:Status", state.status);
	ReadText(node, "Pantry:Reason", state.reason);
	int32 confidence;
	if (node.ReadAttr("Pantry:Confidence", B_INT32_TYPE, 0, &confidence, sizeof(confidence))
			== sizeof(confidence))
		state.confidence = confidence;
	return B_OK;
}


static status_t
WriteOne(BNode& node, Field field, const char* name, const BString& value, int32& changed)
{
	if (name == NULL)
		return B_OK;
	if (value == kRemove) {
		attr_info info;
		if (node.GetAttrInfo(name, &info) == B_OK && node.RemoveAttr(name) == B_OK)
			changed++;
		return B_OK;
	}

	BString current;
	bool had = ReadFieldValue(node, field, name, current);
	if (had && SameValue(field, current, value)) {
		// a number kept as text is rewritten as a number
		attr_info info;
		if (kFields[field].kind != KIND_NUMBER || node.GetAttrInfo(name, &info) != B_OK
				|| info.type == B_INT32_TYPE)
			return B_OK;
	}

	ssize_t written;
	if (kFields[field].kind == KIND_NUMBER) {
		BString number = Normalize(field, value);
		if (number.IsEmpty())
			return B_OK;
		int32 number32 = atoi(number.String());
		node.RemoveAttr(name);	// a changed type needs a fresh attribute
		written = node.WriteAttr(name, B_INT32_TYPE, 0, &number32, sizeof(number32));
		if (written != (ssize_t)sizeof(number32))
			return written < 0 ? (status_t)written : B_IO_ERROR;
	} else {
		// strings are stored with their terminating NUL, as BNode::WriteAttrString does
		written = node.WriteAttr(name, B_STRING_TYPE, 0, value.String(), value.Length() + 1);
		if (written != value.Length() + 1)
			return written < 0 ? (status_t)written : B_IO_ERROR;
	}
	changed++;
	return B_OK;
}


status_t
WriteAttributes(BNode& node, const FieldSet& values, bool twins, int32* changedCount)
{
	int32 changed = 0;
	status_t result = B_OK;
	for (int i = 0; i < F_COUNT; i++) {
		if (values[i].IsEmpty())
			continue;
		status_t status = WriteOne(node, (Field)i, kFields[i].attribute, values[i], changed);
		if (status == B_OK && twins)
			status = WriteOne(node, (Field)i, kFields[i].twin, values[i], changed);
		if (status != B_OK)
			result = status;
	}
	if (changedCount != NULL)
		*changedCount = changed;
	return result;
}


static void
WriteString(BNode& node, const char* name, const BString& value)
{
	if (value.IsEmpty())
		node.RemoveAttr(name);
	else
		node.WriteAttr(name, B_STRING_TYPE, 0, value.String(), value.Length() + 1);
}


status_t
WriteState(BNode& node, const BString& status, int32 confidence, const BString& reason,
	const BString& synced)
{
	WriteString(node, "Pantry:Status", status);
	WriteString(node, "Pantry:Reason", reason);
	WriteString(node, "Pantry:Synced", synced);
	if (status.IsEmpty() || confidence < 0)
		node.RemoveAttr("Pantry:Confidence");
	else
		node.WriteAttr("Pantry:Confidence", B_INT32_TYPE, 0, &confidence, sizeof(confidence));
	return B_OK;
}


static const struct {
	const char*	name;
	const char*	label;
	type_code	type;
	int32		width;
	bool		viewable;
	bool		editable;
} kRegistered[] = {
	{ "Audio:AlbumArtist", "Album artist", B_STRING_TYPE, 120, true, true },
	{ "Audio:Composer", "Composer", B_STRING_TYPE, 120, true, true },
	{ "Audio:Disc", "Disc", B_INT32_TYPE, 40, true, true },
	{ "Audio:ReleaseDate", "Release date", B_STRING_TYPE, 80, true, true },
	{ "Audio:ISRC", "ISRC", B_STRING_TYPE, 100, true, true },
	{ "MusicBrainz:ReleaseID", "MusicBrainz release", B_STRING_TYPE, 200, false, false },
	{ "MusicBrainz:ReleaseGroupID", "MusicBrainz release group", B_STRING_TYPE, 200, false,
		false },
	{ "MusicBrainz:RecordingID", "MusicBrainz recording", B_STRING_TYPE, 200, false, false },
	{ "MusicBrainz:TrackID", "MusicBrainz track", B_STRING_TYPE, 200, false, false },
	{ "MusicBrainz:ArtistID", "MusicBrainz artist", B_STRING_TYPE, 200, false, false },
	{ "MusicBrainz:AlbumArtistID", "MusicBrainz album artist", B_STRING_TYPE, 200, false,
		false },
	{ "Pantry:Status", "Match status", B_STRING_TYPE, 100, true, false },
	{ "Pantry:Confidence", "Match confidence", B_INT32_TYPE, 60, true, false },
	{ "Pantry:Reason", "Match reason", B_STRING_TYPE, 200, false, false }
};


status_t
RegisterAttributes()
{
	BMimeType type("audio");
	BMessage info;
	status_t result = type.GetAttrInfo(&info);
	if (result != B_OK)
		return result;

	bool added = false;
	for (const auto& attribute : kRegistered) {
		bool found = false;
		const char* name;
		for (int32 i = 0; !found && info.FindString("attr:name", i, &name) == B_OK; i++)
			found = strcmp(name, attribute.name) == 0;
		if (found)
			continue;
		// stored as parallel fields: every entry needs one value for each
		info.AddString("attr:name", attribute.name);
		info.AddString("attr:public_name", attribute.label);
		info.AddInt32("attr:type", attribute.type);
		info.AddBool("attr:viewable", attribute.viewable);
		info.AddBool("attr:editable", attribute.editable);
		info.AddInt32("attr:width", attribute.width);
		info.AddInt32("attr:alignment", B_ALIGN_LEFT);
		info.AddString("attr:display_as", "");
		added = true;
	}
	return added ? type.SetAttrInfo(&info) : B_OK;
}
