#include "Genres.h"

#include <algorithm>
#include <set>
#include <sstream>


static std::string
Trim(const std::string& text)
{
	size_t start = text.find_first_not_of(" \t\r\n");
	if (start == std::string::npos)
		return "";
	size_t end = text.find_last_not_of(" \t\r\n");
	return text.substr(start, end - start + 1);
}


static std::string
Lower(std::string text)
{
	for (char& c : text) {
		if (c >= 'A' && c <= 'Z')
			c += 'a' - 'A';
	}
	return text;
}


std::string
GenreList::Key(const std::string& text)
{
	std::string key;
	for (unsigned char c : text) {
		if (c == '&') {
			key += " and ";
		} else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c >= 0x80) {
			key += c;
		} else if (c >= 'A' && c <= 'Z') {
			key += (char)(c + 'a' - 'A');
		} else
			key += ' ';
	}
	std::string out;
	bool space = true;
	for (char c : key) {
		if (c == ' ') {
			if (!space)
				out += ' ';
			space = true;
		} else {
			out += c;
			space = false;
		}
	}
	while (!out.empty() && out.back() == ' ')
		out.pop_back();
	return out;
}


static std::vector<std::string>
SplitOn(const std::string& text, const std::string& separators)
{
	std::vector<std::string> parts;
	std::string current;
	for (char c : text) {
		if (separators.find(c) != std::string::npos) {
			parts.push_back(Trim(current));
			current.clear();
		} else
			current += c;
	}
	parts.push_back(Trim(current));
	parts.erase(std::remove(parts.begin(), parts.end(), std::string()), parts.end());
	return parts;
}


std::vector<std::string>
GenreList::Split(const std::string& value)
{
	return SplitOn(value, ";");
}


std::string
GenreList::Join(std::vector<std::string> genres)
{
	std::sort(genres.begin(), genres.end(), [](const std::string& a, const std::string& b) {
		return Lower(a) < Lower(b);
	});
	genres.erase(std::unique(genres.begin(), genres.end()), genres.end());
	std::string out;
	for (const std::string& genre : genres)
		out += (out.empty() ? "" : "; ") + genre;
	return out;
}


void
GenreList::Parse(const std::string& text, bool user)
{
	std::istringstream in(text);
	std::string line;
	std::vector<std::string> stack;		// the parent of each indent level
	bool combined = false;
	while (std::getline(in, line)) {
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		std::string body = Trim(line);
		if (body.empty() || body[0] == '#')
			continue;
		if (body == "[combined]") {
			combined = true;
			continue;
		}
		if (combined) {
			size_t arrow = body.find("=>");
			if (arrow == std::string::npos)
				continue;
			std::vector<std::string> genres = Split(Trim(body.substr(arrow + 2)));
			fCombined[Key(Trim(body.substr(0, arrow)))] = genres;
			continue;
		}

		size_t depth = 0;
		while (depth < line.size() && line[depth] == '\t')
			depth++;
		std::string name = body, aliases;
		size_t equals = body.find('=');
		if (equals != std::string::npos) {
			name = Trim(body.substr(0, equals));
			aliases = body.substr(equals + 1);
		}
		GenreEntry entry;
		entry.name = name;
		entry.user = user;
		if (depth > 0 && depth <= stack.size())
			entry.parent = stack[depth - 1];
		stack.resize(depth);
		stack.push_back(name);
		fEntries.push_back(entry);
		fAlias[Key(name)] = name;
		AddAliases(name, aliases, user);
	}
}


void
GenreList::AddAliases(const std::string& name, const std::string& spellings, bool user)
{
	for (const std::string& alias : Split(spellings)) {
		auto taken = fAlias.find(Key(alias));
		if (taken != fAlias.end() && taken->second != name)
			continue;
		fAlias[Key(alias)] = name;
		if (Key(alias) != Key(name))
			(user ? fUserAliases : fBuiltinAliases)[name].push_back(alias);
	}
}


std::vector<std::string>
GenreList::BuiltinAliases(const std::string& name) const
{
	auto found = fBuiltinAliases.find(name);
	return found == fBuiltinAliases.end() ? std::vector<std::string>() : found->second;
}


std::vector<std::string>
GenreList::Aliases(const std::string& name) const
{
	std::vector<std::string> all = BuiltinAliases(name);
	auto found = fUserAliases.find(name);
	if (found != fUserAliases.end())
		all.insert(all.end(), found->second.begin(), found->second.end());
	return all;
}


GenreList
GenreList::Make(const std::vector<std::string>& userLines)
{
	GenreList list;
	list.Parse(kBuiltinGenres, false);
	for (const std::string& line : userLines) {
		std::string name = Trim(line);
		std::string parent, aliases;
		size_t equals = name.find('=');
		if (equals != std::string::npos) {
			aliases = name.substr(equals + 1);
			name = Trim(name.substr(0, equals));
		}
		size_t arrow = name.find('>');
		if (arrow != std::string::npos) {
			parent = Trim(name.substr(0, arrow));
			name = Trim(name.substr(arrow + 1));
		}
		if (name.empty())
			continue;
		if (list.Has(name)) {
			list.AddAliases(name, aliases, true);
			continue;
		}
		if (list.fAlias.count(Key(name)) != 0)
			continue;
		GenreEntry entry;
		entry.name = name;
		entry.user = true;
		if (list.Has(parent))
			entry.parent = parent;
		list.fEntries.push_back(entry);
		list.fAlias[Key(name)] = name;
		list.AddAliases(name, aliases, true);
	}
	return list;
}


std::vector<std::string>
GenreList::TopLevel() const
{
	std::vector<std::string> names;
	for (const GenreEntry& entry : fEntries) {
		if (entry.parent.empty())
			names.push_back(entry.name);
	}
	return names;
}


std::vector<std::string>
GenreList::Children(const std::string& parent) const
{
	std::vector<std::string> names;
	for (const GenreEntry& entry : fEntries) {
		if (entry.parent == parent)
			names.push_back(entry.name);
	}
	return names;
}


bool
GenreList::Has(const std::string& name) const
{
	for (const GenreEntry& entry : fEntries) {
		if (entry.name == name)
			return true;
	}
	return false;
}


std::string
GenreList::Canonical(const std::string& spelling) const
{
	auto found = fAlias.find(Key(spelling));
	return found == fAlias.end() ? std::string() : found->second;
}


bool
GenreList::IsPlaceholderWord(const std::string& text)
{
	std::string key = Key(text);
	return key == "misc" || key == "other" || key == "unknown" || key == "none"
		|| key == "genre" || key == "needs research";
}


std::string
GenreList::Choose(const std::vector<std::string>& sourced) const
{
	std::vector<std::string> known;
	bool any = false;
	for (const std::string& words : sourced) {
		if (Trim(words).empty())
			continue;
		any = true;
		GenreResult result = Clean(words);
		if (!result.unknown.empty())
			continue;
		for (const std::string& genre : Split(result.value))
			known.push_back(genre);
	}
	if (known.empty())
		return any ? Placeholder() : std::string();
	return Join(known);
}


bool
GenreList::Resolve(const std::string& piece, std::vector<std::string>& out) const
{
	std::string key = Key(piece);
	auto combined = fCombined.find(key);
	if (combined != fCombined.end()) {
		out.insert(out.end(), combined->second.begin(), combined->second.end());
		return true;
	}
	auto alias = fAlias.find(key);
	if (alias != fAlias.end()) {
		out.push_back(alias->second);
		return true;
	}

	// a list in one piece: "Funk, R&B", "Soul / Funk", "Pop+Funk", "Funk and Soul"
	std::vector<std::string> parts = SplitOn(piece, ",/+");
	if (parts.size() < 2) {
		std::string lowered = " " + Lower(piece) + " ";
		size_t and_ = lowered.find(" and ");
		size_t amp = piece.find(" & ");
		if (and_ != std::string::npos)
			parts = { Trim(piece.substr(0, and_)), Trim(piece.substr(and_ + 4)) };
		else if (amp != std::string::npos)
			parts = { Trim(piece.substr(0, amp)), Trim(piece.substr(amp + 3)) };
	}
	if (parts.size() < 2)
		return false;
	std::vector<std::string> found;
	for (const std::string& part : parts) {
		if (!Resolve(part, found))
			return false;
	}
	out.insert(out.end(), found.begin(), found.end());
	return true;
}


GenreResult
GenreList::Clean(const std::string& raw) const
{
	GenreResult result;
	std::vector<std::string> genres;
	for (const std::string& piece : Split(raw)) {
		if (IsPlaceholderWord(piece) && fAlias.count(Key(piece)) == 0) {
			result.unknown.push_back(piece);
			genres.push_back(Placeholder());
		} else if (!Resolve(piece, genres)) {
			result.unknown.push_back(piece);
			genres.push_back(piece);
		}
	}
	// a sub-genre is written with its parents
	for (size_t i = 0; i < genres.size(); i++) {
		for (const GenreEntry& entry : fEntries) {
			if (entry.name == genres[i] && !entry.parent.empty())
				genres.push_back(entry.parent);
		}
	}
	result.value = Join(genres);
	result.changed = result.value != Trim(raw);
	return result;
}
