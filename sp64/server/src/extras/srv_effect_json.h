// srv_effect_json.h - a small JSON reader for the effect specs (no third-party dependency): the server only has
// to read object/array/string/number/bool/null trees, and an error must name the offset. SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stddef.h>
#include <string>
#include <utility>
#include <vector>

namespace srveffects {

struct JsonValue
{
	enum Type { kNull = 0, kBool, kNumber, kString, kArray, kObject };

	Type type = kNull;
	bool boolean = false;
	double number = 0.0;
	std::string string;
	std::vector<JsonValue> array;
	std::vector<std::pair<std::string, JsonValue>> object;

	// null when absent or of the wrong type, so callers can write spec.member("color")->at(2) with one check
	const JsonValue* member(const char* name) const;
	const JsonValue* at(size_t i) const;
	bool isNumber() const { return type == kNumber; }
};

// Parses one JSON document. On failure out is left unspecified and error says what and where.
bool ParseJson(const std::string& text, JsonValue& out, std::string& error);

// Reads a whole file (UTF-8); false when it cannot be opened or is empty.
bool ReadFileText(const std::string& path, std::string& out, std::string& error);

}  // namespace srveffects
