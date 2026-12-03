// Fuzzes the evox bytecode deserializer (ex_bytecode_load), which rebuilds compiled
// scripts from a saved image (baked .evox resources), then walks the type table it read.
#include <stddef.h>
#include <stdint.h>
#include "evox_common.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	FuzzHost fh;
	ex_bytecode* bc = ex_bytecode_load(&fh.host, data, size);
	if (!bc) return 0;
	u32 n = ex_bytecode_type_count(bc);
	volatile u32 sink = 0;
	for (u32 i = 0; i < n; ++i) {
		const ex_type* t = ex_bytecode_type(bc, i);
		if (t) sink = sink + 1;
	}
	ex_bytecode_destroy(bc);
	return 0;
}
