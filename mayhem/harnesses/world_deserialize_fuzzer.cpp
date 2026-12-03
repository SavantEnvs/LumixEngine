// Fuzzes the binary world/prefab loader, World::deserialize (src/engine/world.cpp): header and
// legacy-header handling, the module list, LZ4 decompression of the body, entity transforms,
// names, hierarchy, and every registered module's deserialize() (core and evox here), the same
// call the engine makes when it opens a saved .unv world or instantiates a prefab.
// The engine is created once, headless, as src/tests/evox_module_tests.cpp does (static plugin
// "evox" only, no renderer), with an in-memory file system that holds no files. A fresh World is
// created for each input and destroyed after it.
// The engine's stdout log sink is removed after creation: every corrupt input logs "Wrong or
// corrupted file", and printing that per input only slows fuzzing. Engine's constructor
// (src/engine/engine.cpp:65-66) registers exactly two callbacks, logToFile (index 0, a no-op here:
// the in-memory file system opens no log file) and logToDebugOutput (index 1, fputs to stdout);
// nothing else in this binary registers one. Index 1 is dropped once, before any input runs.
#include <stddef.h>
#include <stdint.h>
#include "core/allocator.h"
#include "core/debug.h"
#include "core/log.h"
#include "core/log_callback.h"
#include "core/path.h"
#include "core/profiler.h"
#include "core/stream.h"
#include "engine/engine.h"
#include "engine/file_system.h"
#include "engine/world.h"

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

Engine* engine() {
	static Engine* e = [] {
		debug::init(getGlobalAllocator());
		profiler::init(getGlobalAllocator());
		static const char* static_plugins[] = {"evox"};
		Engine::InitArgs args;
		args.static_plugins = static_plugins;
		args.file_system = UniquePtr<MemoryFileSystem>::create(getGlobalAllocator()).move();
		Engine* created = Engine::create(static_cast<Engine::InitArgs&&>(args), getGlobalAllocator()).detach();
		if (created) detail::getLogCallback().swapAndPop(1);
		return created;
	}();
	return e;
}
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	Engine* e = engine();
	if (!e) return 0;
	World& world = e->createWorld();
	InputMemoryStream blob(data, size);
	EntityMap entity_map(getGlobalAllocator());
	WorldVersion version;
	(void)world.deserialize(blob, entity_map, version);
	e->destroyWorld(world);
	return 0;
}
