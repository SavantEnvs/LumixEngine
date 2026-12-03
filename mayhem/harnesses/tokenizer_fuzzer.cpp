// Fuzzes the engine's text-asset tokenizer (src/core/tokenizer.cpp), the parser behind
// materials (.mat), model .meta files, editor settings and resource lists: the raw token stream,
// consumeVariant() (numbers, strings, vectors, booleans) and the key = value parse() with a
// descriptor table of every item type, as Material::load / model meta use it.
#include <stddef.h>
#include <stdint.h>
#include "core/tokenizer.h"
#include "core/string.h"

using namespace Lumix;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	StringView content((const char*)data, (u32)size);
	{
		Tokenizer t(content, "fuzz");
		for (;;) {
			Tokenizer::Token tok = t.tryNextToken();
			if (!tok) break;
		}
	}
	{
		Tokenizer t(content, "fuzz");
		for (int i = 0; i < 64; ++i) {
			Tokenizer::Variant v = t.consumeVariant();
			if (v.type == Tokenizer::Variant::NONE) break;
		}
	}
	bool b = false; float f = 0; i32 i = 0; u32 u = 0;
	StringView s, arr;
	const ParseItemDesc descs[] = {
		ParseItemDesc("enabled", &b), ParseItemDesc("scale", &f), ParseItemDesc("layer", &i),
		ParseItemDesc("count", &u), ParseItemDesc("name", &s), ParseItemDesc("items", &arr, true),
	};
	parse(content, "fuzz", Span(descs));
	return 0;
}
