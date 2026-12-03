// Fuzzes the evox scripting language front end and back end: tokenizer, parser,
// typechecker, IR and bytecode emission (ex_module_compile + ex_bytecode_compile),
// the path every .evox script in a Lumix project goes through. The script is not run.
#include <stddef.h>
#include <stdint.h>
#include <string>
#include "evox_common.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	// evoxc passes a NUL-terminated copy of the file; do the same.
	std::string source((const char*)data, size);
	FuzzHost fh;
	ex_module* module = ex_module_create(&fh.host);
	if (!module) return 0;
	ex_string_view src = {source.c_str(), (i64)source.size()};
	ex_string_view name = {"fuzz.evox", 9};
	if (ex_module_compile(module, src, name, &fuzz_no_imports, nullptr)) {
		ex_bytecode_compile_options opts = {true};
		ex_bytecode* bc = ex_bytecode_compile(module, &fh.host, &opts);
		if (bc) ex_bytecode_destroy(bc);
	}
	ex_module_destroy(module);
	return 0;
}
