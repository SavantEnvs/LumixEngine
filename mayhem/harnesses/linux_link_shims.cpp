// Two symbols engine_merged needs on Linux that no upstream Linux translation unit provides at
// this revision (upstream's own Linux `tests` link fails the same way):
//  * Lumix::os::getClipboardText — implemented only in src/core/win/os.cpp; ui.cpp's paste
//    handling (Document::inputKey) references it. A headless fuzz process has no clipboard, so
//    this returns "no clipboard text" (nullptr), as the Windows version does when it is empty.
//  * Lumix::HashFunc<StringView>::get — defined inline in engine/engine_hash_funcs.h, but the
//    TUs that instantiate HashMap<StringView, ...> never include that header, so no definition
//    is ever emitted. Taking its address here emits upstream's own inline definition.
#include "core/os.h"
#include "core/string.h"
#include "engine/engine_hash_funcs.h"

namespace Lumix {
namespace os {
const char* getClipboardText(IAllocator&) { return nullptr; }
}
u32 (*volatile lumix_fuzz_keep_hash_stringview)(const StringView&) = &HashFunc<StringView>::get;
}
