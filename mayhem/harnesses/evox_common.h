// Shared host setup for the evox harnesses: a default arena and silent diagnostics,
// created fresh for every input so no state survives between inputs.
#pragma once
#include <stdlib.h>
#include <string.h>
#include "capi.h"
#include "arena.h"

static void fuzz_print(void*, ex_string_view) {}

struct FuzzHost {
	ex_host host;
	FuzzHost() {
		memset(&host, 0, sizeof(host));
		ex_default_arena_create(&host.arena);
		host.print = &fuzz_print;
	}
	~FuzzHost() { ex_default_arena_destroy(&host.arena); }
};

// Imports are not resolved: the fuzz input is the whole program (a failed import is
// a normal compile error the compiler reports).
static int fuzz_no_imports(void*, ex_string_view, ex_string_view, ex_string_view*) { return 0; }
