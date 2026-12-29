#ifndef GENRES_H
#define GENRES_H

#include <map>
#include <string>
#include <vector>


struct GenreEntry {
	std::string	name;
	std::string	parent;		// empty for a top-level genre
	bool		user = false;	// added by the person, not part of the built-in list
};

struct GenreResult {
	std::string					value;		// the cleaned value, genres sorted, joined by "; "
	std::vector<std::string>	unknown;	// pieces that match no genre; kept as they were
	bool						changed = false;
};

class GenreList {
public:
	// The built-in list followed by the user's own additions. A line is "Parent > Name" for a
	// sub-genre or just "Name", and may end with "= spelling; spelling" for spellings that
	// become that genre. A line naming a built-in genre only adds spellings to it.
	static GenreList Make(const std::vector<std::string>& userLines);
	static GenreList Builtin() { return Make({}); }

	// Parses list text in the format of genres.txt.
	void Parse(const std::string& text, bool user);

	const std::vector<GenreEntry>&	All() const { return fEntries; }
	std::vector<std::string>		TopLevel() const;
	std::vector<std::string>		Children(const std::string& parent) const;
	// The other spellings that become this genre: the built-in ones, then the person's own.
	std::vector<std::string>		BuiltinAliases(const std::string& name) const;
	std::vector<std::string>		Aliases(const std::string& name) const;
	bool							Has(const std::string& name) const;

	// The genre a spelling stands for, or empty.
	std::string	Canonical(const std::string& spelling) const;
	// Cleans a stored value that may name several genres separated by ; , / or +.
	GenreResult	Clean(const std::string& raw) const;
	// Genres written as one value: sorted, joined with "; ".
	static std::string Join(std::vector<std::string> genres);
	static std::vector<std::string> Split(const std::string& value);

	// The genre a source's words come to: every one the list knows (with parents), sorted. If
	// the source gave words and none is known, the placeholder.
	std::string	Choose(const std::vector<std::string>& sourced) const;
	// Not a genre of the list and never offered: it stands for "nobody has looked yet".
	static std::string Placeholder() { return "Needs Research"; }
	static bool IsPlaceholderWord(const std::string& text);

	// What spellings are made equal: case, hyphens, slashes, & and "and".
	static std::string Key(const std::string& text);

private:
	bool	Resolve(const std::string& piece, std::vector<std::string>& out) const;

	std::vector<GenreEntry>								fEntries;
	std::map<std::string, std::string>					fAlias;		// key -> genre
	std::map<std::string, std::vector<std::string>>	fBuiltinAliases;	// genre -> spellings
	std::map<std::string, std::vector<std::string>>	fUserAliases;
	void	AddAliases(const std::string& name, const std::string& spellings, bool user);
	std::map<std::string, std::vector<std::string>>	fCombined;	// key -> genres
};

// The text of the built-in list.
extern const char* const kBuiltinGenres;

#endif
