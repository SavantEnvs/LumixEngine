// Fuzzes Lumix's UI document language (.ui files): ui::Document::parse (elements, attributes,
// style blocks, units, colors), then layout (computeLayout), with the mock font/image/sprite
// managers the engine's own UI tests use (src/tests/common.h). Rendering is not fuzzed: with the
// mock font manager, Draw2D::addText would dereference a fake font handle.
// A fresh Document is built per input; the only state kept across inputs is the once-only
// debug/profiler initialisation the engine's test runner also does before any engine code.
#include <stddef.h>
#include <stdint.h>
#include "tests/common.h"
#include "core/debug.h"
#include "core/profiler.h"

namespace Lumix {
int test_count = 0;
int passed_count = 0;
}

using namespace Lumix;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	static bool inited = [] {
		debug::init(getGlobalAllocator());
		profiler::init(getGlobalAllocator());
		return true;
	}();
	(void)inited;
	MockDocument doc;
	doc.m_suppress_logging = true;
	if (!doc.parse(StringView((const char*)data, (u32)size), "fuzz.ui")) return 0;
	doc.computeLayout(Vec2(800, 600));
	return 0;
}
