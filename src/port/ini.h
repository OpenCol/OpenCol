/* ini.h -- OPENCOL.INI: opencol's settings in a file a person reads and edits. [Section] lines,
 * key = value lines and ; comments; a file of bare key=value lines (OPENCOL.CFG, OpenCol 0.6's)
 * reads the same, and ini_convert writes it again as an OPENCOL.INI.
 *
 * Each key opencol knows has one section (ini.cpp's table) and is the only one of its name, so a
 * key is found in any section. A key set again keeps its line and its place; a new one takes the
 * line "; key = ..." of its section if the file has one (the skeleton lists every key so), else
 * goes last in its section. The lines opencol does not know, and the comments, are kept. */
#ifndef OPENCOL_INI_H
#define OPENCOL_INI_H
#include <string>
#include <utility>
#include <vector>

struct Ini {
    std::vector<std::string> lines; /* the file's, as they are */
};

/* the skeleton of a new OPENCOL.INI: its sections, each key's line commented out and explained */
Ini ini_new(void);
/* path's lines into ini; false (ini empty) when there is no such file */
bool ini_load(Ini &ini, const std::string &path);
/* the keys and values in the file's order, the comments and sections left out */
std::vector<std::pair<std::string, std::string>> ini_entries(const Ini &ini);
/* the keys and values of one section, in its order */
std::vector<std::pair<std::string, std::string>> ini_section_entries(const Ini &ini, const char *section);
/* key's value, "" when the file has none */
std::string ini_get(const Ini &ini, const std::string &key);
/* a key not in the file goes to section, else its own (ini.cpp's table, [Rules] for a rule
 * option's name, [Other] for one opencol does not know) */
void ini_set(Ini &ini, const std::string &key, const std::string &value, const char *section = nullptr);
void ini_remove(Ini &ini, const std::string &key);
/* [Rules] made whole: OpenCol 0.7's rules = NAME:VALUE,... line becomes a line for each option it
 * names, and each rule option the file lacks gets its line, at its default (rules.h), its
 * description above it; true if the file changed */
bool ini_rules_lines(Ini &ini);
/* written beside path first, then put in its place; false when it cannot be written */
bool ini_save(const Ini &ini, const std::string &path);
/* the settings in old (OPENCOL.CFG's key=value lines) as a new OPENCOL.INI at path */
bool ini_convert(const std::string &old, const std::string &path);

#endif
