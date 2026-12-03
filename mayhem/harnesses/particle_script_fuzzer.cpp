// Fuzzes the particle script (.pat) compiler (src/renderer/editor/particle_script_compiler.h):
// its tokenizer, parser, constant folding, IR and bytecode emission, through its public
// ParticleScriptCompiler::compile(path, code, output), as the engine's own tests drive it.
// Imports are not resolved: the in-memory file system (copied from
// src/tests/particle_script_compiler_tests.cpp) holds no files.
#include <stddef.h>
#include <stdint.h>
#include "core/log.h"
#include "core/string.h"
#include "core/stream.h"
#include "core/path.h"
#include "core/debug.h"
#include "core/profiler.h"
#include "engine/file_system.h"
#include "renderer/editor/particle_script_compiler.h"

using namespace Lumix;

namespace {
struct MemoryFileSystem : FileSystem {
	bool saveContentSync(const struct Path&, Span<const u8>) override { return true; }
	bool getContentSync(const struct Path&, struct OutputMemoryStream&) override { return false; }
	const char* getEngineDataDir() override { return ""; }
	u64 getLastModified(StringView) override { return 0; }
	bool copyFile(StringView, StringView) override { return false; }
	bool moveFile(StringView, StringView) override { return false; }
	bool deleteFile(StringView) override { return false; }
	bool fileExists(StringView) override { return false; }
	bool dirExists(StringView) override { return false; }
	FileIterator* createFileIterator(StringView) override { return nullptr; }
	bool open(StringView, os::InputFile&) override { return false; }
	bool open(StringView, os::OutputFile&) override { return false; }
	void mount(StringView, StringView) override {}
	bool getFullPath(StringView path, Path& out) const override { out = Path(path); return true; }
	void processCallbacks() override {}
	bool hasWork() override { return false; }
	AsyncHandle getContent(const Path&, const ContentCallback&) override { return AsyncHandle::invalid(); }
	void cancel(AsyncHandle) override {}
};
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	static bool inited = [] {
		debug::init(getGlobalAllocator());
		profiler::init(getGlobalAllocator());
		return true;
	}();
	(void)inited;
	// The tests pass NUL-terminated source text; keep that property.
	// (No <string>: <stdio.h>'s EOF macro clashes with the compiler's EOF token enum.)
	OutputMemoryStream code(getGlobalAllocator());
	code.write(data, size);
	code.write('\0');
	MemoryFileSystem fs;
	ParticleScriptCompiler compiler(fs, getGlobalAllocator());
	OutputMemoryStream out(getGlobalAllocator());
	compiler.compile(Path("fuzz.pat"), StringView((const char*)code.data(), (u32)size), out);
	return 0;
}
