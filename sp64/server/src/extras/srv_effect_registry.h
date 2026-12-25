// srv_effect_registry.h - reads the effect JSON files into EffectSpec records. SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

#include "srv_effect_spec.h"

namespace srveffects {

struct JsonValue;

// The old SPHeadHalo as data: a solid violet ring above the selected unit's head (id 0).
EffectSpec DefaultHaloSpec();

// One JSON file into a spec. The root must be an object with "id" and "type"; the rest is optional.
bool ParseSpec(const JsonValue& root, EffectSpec& out, std::string& error);

class EffectRegistry
{
public:
	void clear() { m_specs.clear(); }
	void add(const EffectSpec& s) { m_specs.push_back(s); }
	const EffectSpec* find(int32_t id) const;
	const std::vector<EffectSpec>& all() const { return m_specs; }
	size_t size() const { return m_specs.size(); }

	// Reads every *.json of dir. Returns the number loaded; error names the first failure and the file.
	size_t loadDirectory(const std::string& dir, std::string& error);
	// One file. A duplicate id replaces the earlier spec (a later file wins).
	bool loadFile(const std::string& path, std::string& error);

private:
	std::vector<EffectSpec> m_specs;
};

}  // namespace srveffects
