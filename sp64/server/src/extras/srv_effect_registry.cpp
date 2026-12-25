// srv_effect_registry.cpp - JSON -> EffectSpec. SPDX-License-Identifier: GPL-3.0-or-later
#include "srv_effect_registry.h"

#include <io.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <string>

#include "srv_effect_json.h"

namespace srveffects {

namespace {

bool Number(const JsonValue* v, float& out, const char* name, std::string& error)
{
	if (!v)
		return true;  // absent: keep the default
	if (!v->isNumber())
	{
		error = std::string(name) + " must be a number";
		return false;
	}
	out = (float)v->number;
	return true;
}

bool Int(const JsonValue* v, int& out, const char* name, std::string& error)
{
	if (!v)
		return true;
	if (!v->isNumber())
	{
		error = std::string(name) + " must be a number";
		return false;
	}
	out = (int)v->number;
	return true;
}

bool Bool(const JsonValue* v, bool& out, const char* name, std::string& error)
{
	if (!v)
		return true;
	if (v->type != JsonValue::kBool)
	{
		error = std::string(name) + " must be true or false";
		return false;
	}
	out = v->boolean;
	return true;
}

bool Color(const JsonValue* v, float out[4], const char* name, std::string& error)
{
	if (!v)
		return true;
	if (v->type != JsonValue::kArray || v->array.size() < 3 || v->array.size() > 4)
	{
		error = std::string(name) + " must be [r, g, b] or [r, g, b, a]";
		return false;
	}
	for (size_t i = 0; i < v->array.size(); ++i)
	{
		if (!v->array[i].isNumber())
		{
			error = std::string(name) + " must hold numbers";
			return false;
		}
		out[i] = (float)v->array[i].number;
	}
	return true;
}

bool RingFrom(const JsonValue& r, RingSpec& ring, std::string& error)
{
	if (!Number(r.member("radius"), ring.radius, "ring.radius", error)) return false;
	if (!Number(r.member("height"), ring.height, "ring.height", error)) return false;
	if (!Number(r.member("width"), ring.width, "ring.width", error)) return false;
	if (!Int(r.member("segments"), ring.segments, "ring.segments", error)) return false;
	if (!Int(r.member("sprites"), ring.sprites, "ring.sprites", error)) return false;
	if (!Color(r.member("color"), ring.rgba, "ring.color", error)) return false;
	if (!Bool(r.member("textured"), ring.textured, "ring.textured", error)) return false;
	if (!Bool(r.member("additive"), ring.additive, "ring.additive", error)) return false;
	if (!Bool(r.member("depthTest"), ring.depthTest, "ring.depthTest", error)) return false;
	if (!Number(r.member("loopMs"), ring.loopMs, "ring.loopMs", error)) return false;
	if (const JsonValue* t = r.member("texture"))
	{
		if (t->type != JsonValue::kString)
		{
			error = "ring.texture must be a string";
			return false;
		}
		ring.texture = t->string;
	}
	if (const JsonValue* cyc = r.member("cycle"))
	{
		if (cyc->type != JsonValue::kArray)
		{
			error = "ring.cycle must be an array";
			return false;
		}
		for (size_t i = 0; i < cyc->array.size(); ++i)
		{
			const JsonValue& k = cyc->array[i];
			RingKeyframe f;
			if (!Number(k.member("t"), f.t, "cycle.t", error)) return false;
			if (!Number(k.member("height"), f.height, "cycle.height", error)) return false;
			if (!Number(k.member("scale"), f.scale, "cycle.scale", error)) return false;
			if (!Number(k.member("alpha"), f.alpha, "cycle.alpha", error)) return false;
			if (f.t < 0.0f || f.t > 1.0f)
			{
				error = "cycle.t must be within 0..1";
				return false;
			}
			if (!ring.cycle.empty() && f.t < ring.cycle.back().t)
			{
				error = "cycle.t must not decrease";
				return false;
			}
			ring.cycle.push_back(f);
		}
	}
	if (ring.width < 0.02f || ring.width > 0.5f)
	{
		error = "ring.width must be within 0.02..0.5";
		return false;
	}
	if (ring.segments < 8 || ring.segments > 512)
	{
		error = "ring.segments must be within 8..512";
		return false;
	}
	if (ring.sprites < 0 || ring.sprites > 256)
	{
		error = "ring.sprites must be within 0..256";
		return false;
	}
	return true;
}

}  // namespace

EffectSpec DefaultHaloSpec()
{
	EffectSpec s;
	s.id = 0;
	s.type = EffectType::kHalo;
	s.typeName = "SP_HALO";
	s.selectedOnly = true;
	s.ring.radius = 26.0f;
	s.ring.height = 12.0f;
	s.ring.width = 0.35f;
	s.ring.segments = 96;
	s.ring.sprites = 24;
	s.ring.rgba[0] = 0.55f;
	s.ring.rgba[1] = 0.20f;
	s.ring.rgba[2] = 1.00f;
	s.ring.rgba[3] = 0.90f;
	s.ring.additive = true;
	s.ring.depthTest = false;
	return s;
}

bool ParseSpec(const JsonValue& root, EffectSpec& out, std::string& error)
{
	if (root.type != JsonValue::kObject)
	{
		error = "the root must be an object";
		return false;
	}
	out = EffectSpec();
	if (!Int(root.member("id"), out.id, "id", error)) return false;
	const JsonValue* type = root.member("type");
	if (!type || type->type != JsonValue::kString)
	{
		error = "type must be a string";
		return false;
	}
	out.typeName = type->string;
	if (out.typeName == "SP_HALO" || out.typeName == "halo")
		out.type = EffectType::kHalo;
	else if (out.typeName == "SP_RING" || out.typeName == "ring" || out.typeName == "SP_RING_WAVE")
		out.type = EffectType::kRingWave;
	else if (out.typeName == "SP_AURA" || out.typeName == "aura" || out.typeName == "SP_GROUND_AURA")
		out.type = EffectType::kGroundAura;
	else
	{
		error = "unknown type " + out.typeName;
		return false;
	}
	if (const JsonValue* p = root.member("promotion"))
	{
		if (p->type != JsonValue::kString)
		{
			error = "promotion must be a string";
			return false;
		}
		out.promotion = p->string;
	}
	if (!Bool(root.member("selectedOnly"), out.selectedOnly, "selectedOnly", error)) return false;

	if (out.type == EffectType::kHalo)
		out.ring = DefaultHaloSpec().ring;
	if (const JsonValue* r = root.member("ring"))
	{
		if (r->type != JsonValue::kObject)
		{
			error = "ring must be an object";
			return false;
		}
		if (!RingFrom(*r, out.ring, error))
			return false;
	}
	if (const JsonValue* layers = root.member("layers"))
	{
		if (layers->type != JsonValue::kArray)
		{
			error = "layers must be an array";
			return false;
		}
		if (layers->array.size() > 7)
			out.layers.reserve(7);
		for (size_t i = 0; i < layers->array.size() && i < 7; ++i)
		{
			const JsonValue& l = layers->array[i];
			AuraLayerSpec a;
			if (!Color(l.member("color"), a.rgba, "layers.color", error)) return false;
			if (!Number(l.member("height"), a.height, "layers.height", error)) return false;
if (!Number(l.member("radius"), a.radius, "layers.radius", error)) return false;
			if (a.height < 0.0f || a.height > 1.0f)
			{
				error = "layers.height must be within 0..1";
				return false;
			}
			out.layers.push_back(a);
		}
	}
	if (out.layers.empty())
	{
		// evenly spaced from the feet to the waist (the design's default)
		for (int i = 0; i < 7; ++i)
		{
			AuraLayerSpec a;
			a.height = 0.5f * (float)(i + 1) / 7.0f;
			out.layers.push_back(a);
		}
	}
	return true;
}

const EffectSpec* EffectRegistry::find(int32_t id) const
{
	for (size_t i = 0; i < m_specs.size(); ++i)
		if (m_specs[i].id == id)
			return &m_specs[i];
	return nullptr;
}

bool EffectRegistry::loadFile(const std::string& path, std::string& error)
{
	std::string text;
	if (!ReadFileText(path, text, error))
		return false;
	JsonValue root;
	std::string jsonError;
	if (!ParseJson(text, root, jsonError))
	{
		error = path + ": " + jsonError;
		return false;
	}
	EffectSpec spec;
	if (!ParseSpec(root, spec, jsonError))
	{
		error = path + ": " + jsonError;
		return false;
	}
	for (size_t i = 0; i < m_specs.size(); ++i)
	{
		if (m_specs[i].id == spec.id)
		{
			m_specs[i] = spec;
			return true;
		}
	}
	m_specs.push_back(spec);
	return true;
}

size_t EffectRegistry::loadDirectory(const std::string& dir, std::string& error)
{
	if (dir.empty())
		return 0;
	struct _finddata_t fd;
	const std::string pattern = dir + "\\*.json";
	intptr_t h = _findfirst(pattern.c_str(), &fd);
	if (h == -1)
	{
		error = "no *.json in " + dir;
		return 0;
	}
	size_t loaded = 0;
	do
	{
		if (fd.attrib & _A_SUBDIR)
			continue;
		std::string fileError;
		if (loadFile(dir + "\\" + fd.name, fileError))
			++loaded;
		else if (error.empty())
			error = fileError;
	} while (_findnext(h, &fd) == 0);
	_findclose(h);
	return loaded;
}

}  // namespace srveffects
