// Fuzzes the animation plugin's resource loaders as the engine loads them from a compiled resource
// file (.lumix/resources/<hash>.res): Resource::fileLoaded (src/engine/resource.cpp) checks the
// CompiledResourceHeader, LZ4-decompresses a compressed body, and hands it to the resource's load():
//   data[0] even -> anim::Controller::load (src/animation/controller.cpp): inputs, animation slots and
//                   entries (each one loads its Animation dependency), and the baked node tree
//                   (deserializeNode in src/animation/nodes.cpp)
//   data[0] odd  -> PropertyAnimation::load (src/animation/property_animation.cpp): curves and frames
// data[1..] is the .res file's content. Animation::load is not reached: it needs the renderer's
// Model manager, which this headless engine does not have.
// The engine is created once, headless, like the world_deserialize harness (static plugin
// "animation" only, whose AnimationSystem registers its resource managers on the engine's hub), with
// an in-memory file system. Its getContent() queues each request; processCallbacks() answers the
// request for the fuzzed resource with the input and every other request (a controller's Animation
// dependencies) with "not found", as the real file system does for a missing file.
// Per input: load the resource through the hub, deliver the queued file callbacks, release it, then
// destroy every resource in the three animation managers, so no resource outlives the input. The
// engine's stdout log sink is removed once after creation (see world_deserialize_fuzzer.cpp).
#include <stddef.h>
#include <stdint.h>
#include "animation/controller.h"
#include "animation/property_animation.h"
#include "animation/animation.h"
#include "core/allocator.h"
#include "core/array.h"
#include "core/debug.h"
#include "core/log.h"
#include "core/log_callback.h"
#include "core/path.h"
#include "core/profiler.h"
#include "core/stream.h"
#include "engine/engine.h"
#include "engine/file_system.h"
#include "engine/resource.h"
#include "engine/resource_manager.h"

using namespace Lumix;

namespace {
Span<const u8> g_input;
Path g_input_path;

struct MemoryFileSystem : FileSystem {
	struct Request {
		Path path;
		ContentCallback cb;
		u32 id;
	};
	explicit MemoryFileSystem(IAllocator& allocator) : m_requests(allocator) {}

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
	bool hasWork() override { return !m_requests.empty(); }

	AsyncHandle getContent(const Path& path, const ContentCallback& cb) override {
		Request& r = m_requests.emplace();
		r.path = path;
		r.cb = cb;
		r.id = ++m_last_id;
		return AsyncHandle(r.id);
	}

	void cancel(AsyncHandle handle) override {
		for (u32 i = 0; i < (u32)m_requests.size(); ++i) {
			if (m_requests[i].id == handle.value) {
				m_requests.erase(i);
				return;
			}
		}
	}

	void processCallbacks() override {
		while (!m_requests.empty()) {
			const Request r = m_requests[0];
			m_requests.erase(0);
			if (r.path == g_input_path) r.cb.invoke(g_input, true);
			else r.cb.invoke(Span<const u8>(), false);
		}
	}

	Array<Request> m_requests;
	u32 m_last_id = 0;
};

MemoryFileSystem* g_fs = nullptr;

Engine* engine() {
	static Engine* e = [] {
		debug::init(getGlobalAllocator());
		profiler::init(getGlobalAllocator());
		static const char* static_plugins[] = {"animation"};
		Engine::InitArgs args;
		UniquePtr<MemoryFileSystem> fs = UniquePtr<MemoryFileSystem>::create(getGlobalAllocator(), getGlobalAllocator());
		g_fs = fs.get();
		args.static_plugins = static_plugins;
		args.file_system = fs.move();
		Engine* created = Engine::create(static_cast<Engine::InitArgs&&>(args), getGlobalAllocator()).detach();
		if (created) {
			detail::getLogCallback().swapAndPop(1);
			g_fs->processCallbacks();
		}
		return created;
	}();
	return e;
}

void destroyAll(ResourceManagerHub& hub, ResourceType type) {
	if (ResourceManager* manager = hub.get(type)) manager->destroy();
}
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	if (size < 1) return -1;
	Engine* e = engine();
	if (!e) return 0;
	ResourceManagerHub& hub = e->getResourceManager();
	const bool property_animation = data[0] & 1;
	const Path path(property_animation ? "fuzz/input.anp" : "fuzz/input.act");
	// Resource::doLoad requests the compiled file under this name (src/engine/resource.cpp).
	g_input_path = Path(".lumix/resources/", path.getHash(), ".res");
	g_input = Span<const u8>(data + 1, size - 1);

	Resource* res = property_animation ? (Resource*)hub.load<PropertyAnimation>(path) : (Resource*)hub.load<anim::Controller>(path);
	g_fs->processCallbacks();
	if (res) res->decRefCount();
	g_fs->processCallbacks();

	destroyAll(hub, anim::Controller::TYPE);
	destroyAll(hub, PropertyAnimation::TYPE);
	destroyAll(hub, Animation::TYPE);
	g_input = Span<const u8>();
	return 0;
}
