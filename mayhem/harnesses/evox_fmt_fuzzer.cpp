// Fuzzes the evox source formatter (the `evoxc fmt <file>` command): comment-preserving
// tokenizer/parser plus the pretty printer.
#include <stddef.h>
#include <stdint.h>
#include <string>
#include "evox_common.h"

extern "C" ex_result evoxc_format_source(ex_string_view source, ex_arena* arena, ex_string_view* formatted);

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	std::string source((const char*)data, size);
	ex_arena arena;
	ex_default_arena_create(&arena);
	ex_string_view out = {nullptr, 0};
	evoxc_format_source({source.c_str(), (i64)source.size()}, &arena, &out);
	ex_default_arena_destroy(&arena);
	return 0;
}
