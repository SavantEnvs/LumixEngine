// Symbols that Engine::create (static plugins compiled in with --with-tests) pulls into a Linux link
// but that no upstream Linux translation unit of engine_merged provides at this revision. Only the
// world-deserialize target, which creates a headless Engine, links this file.
//  * ImGuiTestEngine hooks: LUMIX_TESTS turns on IMGUI_ENABLE_TEST_ENGINE in imgui; upstream's
//    `tests` project compiles external/imgui_test_engine for them. Headless, no imgui context ever
//    runs, so they are no-ops here.
//  * SceneView::setViewport/makeScreenshot, GameView::forceViewport: referenced by the evox
//    plugin's generated test API (src/evox/evox_capi.gen.h) but defined in the editor, which this
//    build omits (--no-studio). Never called without an editor: abort if they are.
//  * Semaphore::wait(u32): implemented only in src/core/win/sync.cpp. Unused by a headless world
//    load: abort if it is.
//  * HashFunc<EntityRef>::get: inline in engine/engine_hash_funcs.h, never emitted (same cause as
//    HashFunc<StringView> in linux_link_shims.cpp). Taking its address emits upstream's definition.
#include <stdlib.h>
#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"
#include "core/sync.h"
#include "engine/engine_hash_funcs.h"

void ImGuiTestEngineHook_ItemAdd(ImGuiContext*, ImGuiID, const ImRect&, const ImGuiLastItemData*) {}
void ImGuiTestEngineHook_ItemInfo(ImGuiContext*, ImGuiID, const char*, ImGuiItemStatusFlags) {}
void ImGuiTestEngineHook_Log(ImGuiContext*, const char*, ...) {}
const char* ImGuiTestEngine_FindItemDebugLabel(ImGuiContext*, ImGuiID) { return nullptr; }

namespace Lumix {
struct Viewport;
struct SceneView {
	void setViewport(const Viewport& vp);
	void makeScreenshot(StringView path);
};
struct GameView {
	void forceViewport(bool enable, int w, int h);
};
void SceneView::setViewport(const Viewport&) { abort(); }
void SceneView::makeScreenshot(StringView) { abort(); }
void GameView::forceViewport(bool, int, int) { abort(); }
bool Semaphore::wait(u32) { abort(); }
u32 (*volatile lumix_fuzz_keep_hash_entityref)(const EntityRef&) = &HashFunc<EntityRef>::get;
}
