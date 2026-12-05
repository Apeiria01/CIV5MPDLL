// srv_effect_json.cpp - the reader behind srv_effect_json.h. SPDX-License-Identifier: GPL-3.0-or-later
#include "srv_effect_json.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <string>

namespace srveffects {

const JsonValue* JsonValue::member(const char* name) const
{
	if (type != kObject)
		return nullptr;
	for (size_t i = 0; i < object.size(); ++i)
		if (object[i].first == name)
			return &object[i].second;
	return nullptr;
}

const JsonValue* JsonValue::at(size_t i) const
{
	if (type != kArray || i >= array.size())
		return nullptr;
	return &array[i];
}

namespace {

struct Parser
{
	const std::string& s;
	size_t i = 0;
	std::string error;

	explicit Parser(const std::string& text) : s(text) {}

	bool fail(const char* what)
	{
		char buf[160];
		snprintf(buf, sizeof buf, "offset %u: %s", (unsigned)i, what);
		error = buf;
		return false;
	}

	void skip()
	{
		while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r'))
			++i;
	}

	bool value(JsonValue& out)
	{
		skip();
		if (i >= s.size())
			return fail("unexpected end");
		const char c = s[i];
		if (c == '{')
			return object(out);
		if (c == '[')
			return array(out);
		if (c == '"')
		{
			out.type = JsonValue::kString;
			return string(out.string);
		}
		if (c == '-' || (c >= '0' && c <= '9'))
			return number(out);
		if (s.compare(i, 4, "true") == 0)
		{
			i += 4;
			out.type = JsonValue::kBool;
			out.boolean = true;
			return true;
		}
		if (s.compare(i, 5, "false") == 0)
		{
			i += 5;
			out.type = JsonValue::kBool;
			out.boolean = false;
			return true;
		}
		if (s.compare(i, 4, "null") == 0)
		{
			i += 4;
			out.type = JsonValue::kNull;
			return true;
		}
		return fail("unexpected character");
	}

	bool object(JsonValue& out)
	{
		out.type = JsonValue::kObject;
		++i;  // '{'
		skip();
		if (i < s.size() && s[i] == '}')
		{
			++i;
			return true;
		}
		for (;;)
		{
			skip();
			if (i >= s.size() || s[i] != '"')
				return fail("object key must be a string");
			std::string key;
			if (!string(key))
				return false;
			skip();
			if (i >= s.size() || s[i] != ':')
				return fail("expected ':'");
			++i;
			out.object.emplace_back(key, JsonValue());
			if (!value(out.object.back().second))
				return false;
			skip();
			if (i >= s.size())
				return fail("unterminated object");
			if (s[i] == ',')
			{
				++i;
				continue;
			}
			if (s[i] == '}')
			{
				++i;
				return true;
			}
			return fail("expected ',' or '}'");
		}
	}

	bool array(JsonValue& out)
	{
		out.type = JsonValue::kArray;
		++i;  // '['
		skip();
		if (i < s.size() && s[i] == ']')
		{
			++i;
			return true;
		}
		for (;;)
		{
			out.array.emplace_back();
			if (!value(out.array.back()))
				return false;
			skip();
			if (i >= s.size())
				return fail("unterminated array");
			if (s[i] == ',')
			{
				++i;
				continue;
			}
			if (s[i] == ']')
			{
				++i;
				return true;
			}
			return fail("expected ',' or ']'");
		}
	}

	bool string(std::string& out)
	{
		++i;  // opening quote
		for (;;)
		{
			if (i >= s.size())
				return fail("unterminated string");
			const unsigned char c = (unsigned char)s[i++];
			if (c == '"')
				return true;
			if (c < 0x20)
				return fail("control character in string");
			if (c != '\\')
			{
				out.push_back((char)c);
				continue;
			}
			if (i >= s.size())
				return fail("unterminated escape");
			const char e = s[i++];
			switch (e)
			{
			case '"': out.push_back('"'); break;
			case '\\': out.push_back('\\'); break;
			case '/': out.push_back('/'); break;
			case 'b': out.push_back('\b'); break;
			case 'f': out.push_back('\f'); break;
			case 'n': out.push_back('\n'); break;
			case 'r': out.push_back('\r'); break;
			case 't': out.push_back('\t'); break;
			case 'u':
			{
				if (i + 4 > s.size())
					return fail("short \\u escape");
				unsigned cp = 0;
				for (int k = 0; k < 4; ++k)
				{
					const char h = s[i++];
					cp <<= 4;
					if (h >= '0' && h <= '9')
						cp |= unsigned(h - '0');
					else if (h >= 'a' && h <= 'f')
						cp |= unsigned(h - 'a' + 10);
					else if (h >= 'A' && h <= 'F')
						cp |= unsigned(h - 'A' + 10);
					else
						return fail("bad \\u escape");
				}
				// UTF-8 (surrogates are not used by the effect files)
				if (cp < 0x80)
					out.push_back((char)cp);
				else if (cp < 0x800)
				{
					out.push_back((char)(0xC0 | (cp >> 6)));
					out.push_back((char)(0x80 | (cp & 0x3F)));
				}
				else
				{
					out.push_back((char)(0xE0 | (cp >> 12)));
					out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
					out.push_back((char)(0x80 | (cp & 0x3F)));
				}
				break;
			}
			default:
				return fail("bad escape");
			}
		}
	}

	bool number(JsonValue& out)
	{
		const size_t start = i;
		if (i < s.size() && s[i] == '-')
			++i;
		while (i < s.size() && s[i] >= '0' && s[i] <= '9')
			++i;
		if (i < s.size() && s[i] == '.')
		{
			++i;
			while (i < s.size() && s[i] >= '0' && s[i] <= '9')
				++i;
		}
		if (i < s.size() && (s[i] == 'e' || s[i] == 'E'))
		{
			++i;
			if (i < s.size() && (s[i] == '+' || s[i] == '-'))
				++i;
			while (i < s.size() && s[i] >= '0' && s[i] <= '9')
				++i;
		}
		const std::string text = s.substr(start, i - start);
		errno = 0;
		char* end = nullptr;
		const double v = strtod(text.c_str(), &end);
		if (errno != 0 || end == text.c_str() || *end != '\0')
			return fail("bad number");
		out.type = JsonValue::kNumber;
		out.number = v;
		return true;
	}
};

}  // namespace

bool ParseJson(const std::string& text, JsonValue& out, std::string& error)
{
	std::string body = text;
	if (body.size() >= 3 && (unsigned char)body[0] == 0xEF && (unsigned char)body[1] == 0xBB && (unsigned char)body[2] == 0xBF)  // UTF-8 BOM (Set-Content -Encoding UTF8 adds one)
		body = body.substr(3);
	Parser p(body);
	out = JsonValue();
	if (!p.value(out))
	{
		error = p.error;
		return false;
	}
	p.skip();
	if (p.i != text.size())
	{
		error = "trailing characters";
		return false;
	}
	return true;
}

bool ReadFileText(const std::string& path, std::string& out, std::string& error)
{
	FILE* f = nullptr;
	if (fopen_s(&f, path.c_str(), "rb") != 0 || f == nullptr)
	{
		error = "cannot open " + path;
		return false;
	}
	out.clear();
	char buf[8192];
	for (;;)
	{
		const size_t n = fread(buf, 1, sizeof buf, f);
		if (n > 0)
			out.append(buf, n);
		if (n < sizeof buf)
			break;
	}
	const bool bad = ferror(f) != 0;
	fclose(f);
	if (bad || out.empty())
	{
		error = "cannot read " + path;
		return false;
	}
	return true;
}

}  // namespace srveffects
