#!/usr/bin/env bash
# mayhem/build.sh — builds the LumixEngine fuzz harnesses and the evox test suite.
#
# Targets are the engine's in-tree parsers that build without the engine's window/GPU stack:
#   evox_compile, evox_bytecode_load, evox_fmt  -> external/evox (the scripting language)
#   ofbx_load                                    -> external/openfbx (FBX importer)
#   world_deserialize (engine-linked)            -> World::deserialize, binary .unv worlds/prefabs
#   anim_resource (engine-linked)                -> anim::Controller / PropertyAnimation resource loads
# The fuzzed sources are compiled here with $SANITIZER_FLAGS $DEBUG_FLAGS into mayhem/build/fuzz;
# binaries land in mayhem/out/ (both gitignored by mayhem/.gitignore, recreated on every run).
# The test suite (evox's own tests + an OpenFBX known-answer check) is built with normal flags.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
EVOX="$SRC/external/evox"
OFBX="$SRC/external/openfbx"
B="$SRC/mayhem/build"
OUT="$SRC/mayhem/out"
mkdir -p "$B/fuzz" "$B/test" "$OUT"

# SanitizerCoverage on the fuzzed sources (LIB_FUZZING_ENGINE only applies at link time).
COV_FLAGS="-fsanitize=fuzzer-no-link"
FUZZ_CFLAGS="$SANITIZER_FLAGS $COV_FLAGS $DEBUG_FLAGS -O1"
EVOX_C="-std=c11 -D_GNU_SOURCE -I$EVOX -I$SRC/src"
EVOX_CXX="-std=c++20 -I$EVOX -I$SRC/src"

# 1) Sanitized library objects (in parallel).
pids=()
for f in runtime debugger; do
  $CC $FUZZ_CFLAGS $EVOX_C -c "$EVOX/$f.c" -o "$B/fuzz/evox_$f.o" & pids+=($!)
done
for f in parser formatter compiler ir capi platform; do
  $CXX $FUZZ_CFLAGS $EVOX_CXX -c "$EVOX/$f.cpp" -o "$B/fuzz/evox_$f.o" & pids+=($!)
done
# UBSan's `null` check (only) is relaxed on ofbx.cpp: ofbx::load runs `&scene->m_data[0]` on an
# empty array for a 0-byte file (ofbx.cpp:4402, reference binding to null), which halts on the very
# first input libFuzzer runs and stops every fuzz run. ASan still catches real null dereferences.
$CXX $FUZZ_CFLAGS -fno-sanitize=null -std=c++20 -I"$OFBX" -c "$OFBX/ofbx.cpp" -o "$B/fuzz/ofbx.o" & pids+=($!)
$CC  $FUZZ_CFLAGS -I"$OFBX" -c "$OFBX/libdeflate.c" -o "$B/fuzz/libdeflate.o" & pids+=($!)
$CXX $FUZZ_CFLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$B/fuzz/lsan_off.o" & pids+=($!)
$CC  $FUZZ_CFLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/fuzz/standalone_main.o" & pids+=($!)
for p in "${pids[@]}"; do wait "$p"; done

EVOX_OBJS=("$B"/fuzz/evox_*.o)
OFBX_OBJS=("$B/fuzz/ofbx.o" "$B/fuzz/libdeflate.o")

# 2) Each harness twice: libFuzzer binary + run-once standalone reproducer.
link() { # name objs...
  local name="$1"; shift
  $CXX $FUZZ_CFLAGS -std=c++20 -I"$EVOX" -I"$SRC/src" -I"$OFBX" -c "$SRC/mayhem/harnesses/${name}_fuzzer.cpp" -o "$B/fuzz/h_$name.o"
  $CXX $FUZZ_CFLAGS $LIB_FUZZING_ENGINE "$B/fuzz/h_$name.o" "$@" "$B/fuzz/lsan_off.o" -lm -o "$OUT/${name}_fuzzer"
  $CXX $FUZZ_CFLAGS "$B/fuzz/standalone_main.o" "$B/fuzz/h_$name.o" "$@" "$B/fuzz/lsan_off.o" -lm -o "$OUT/${name}_fuzzer-standalone"
}
link evox_compile "${EVOX_OBJS[@]}"
link evox_bytecode_load "${EVOX_OBJS[@]}"
link evox_fmt "${EVOX_OBJS[@]}"
link ofbx_load "${OFBX_OBJS[@]}"

# 2b) The engine itself (core + engine + plugins, one static engine_merged library) with the
#     upstream premake/gmake build, sanitized, for the ui_document target. Upstream builds Linux with
#     gcc (ui_document, particle_script, tokenizer targets); under clang the project's fatal warnings need -w, and fpng's SIMD paths need
#     -msse4.1 -mpclmul (gcc accepts them via target attributes, clang does not).
#     Output: scripts/tmp/gmake (gitignored upstream, `tmp/`); premake also writes
#     src/engine/plugins.inl (gitignored upstream).
(cd "$SRC/scripts" && ./premake5 --with-tests --no-physics --no-navigation --no-studio --no-app gmake)
#     UBSan's nonnull-attribute check (only) is relaxed for engine code: core/array.h moveRange()
#     calls memcpy(dst, nullptr, 0) whenever an empty Array grows, e.g. in every ui::Document
#     constructor, which would halt before any input is parsed. ASan and the rest of UBSan stay on.
UI_RELAX="-fno-sanitize=nonnull-attribute"
ENGINE_FLAGS="$SANITIZER_FLAGS $UI_RELAX $COV_FLAGS $DEBUG_FLAGS -w -msse4.1 -mpclmul"
CFLAGS="$ENGINE_FLAGS" CXXFLAGS="$ENGINE_FLAGS" \
  make -C "$SRC/scripts/tmp/gmake" -j"$MAYHEM_JOBS" config=relwithdebinfo_x64 CC="$CC" CXX="$CXX" engine_merged
ENGINE_LIB="$SRC/scripts/tmp/gmake/bin/RelWithDebInfo/libengine_merged.a"
UI_DEFS="-DSTATIC_PLUGINS -DLUMIX_TESTS -DNDEBUG -D_GLIBCXX_USE_CXX11_ABI=0 -D_ITERATOR_DEBUG_LEVEL=0 -DSTBI_NO_STDIO"
UI_INC="-I$SRC/external -I$SRC/src -I$SRC/src/tests"
ENGINE_LIBS="-Wl,--start-group $ENGINE_LIB -lpthread -lfreetype -lGL -lX11 -ldl -lrt -lXi -lvulkan -Wl,--end-group"
$CXX $FUZZ_CFLAGS $UI_RELAX -std=c++20 -fno-exceptions -fno-rtti -msse4.1 $UI_DEFS $UI_INC -c "$SRC/mayhem/harnesses/linux_link_shims.cpp" -o "$B/fuzz/linux_link_shims.o"
ENGINE_LIBS="$B/fuzz/linux_link_shims.o $ENGINE_LIBS $(pkg-config --libs gtk+-3.0)"
link_engine() { # name: harness linked against engine_merged
  local name="$1"
  $CXX $FUZZ_CFLAGS $UI_RELAX -std=c++20 -fno-exceptions -fno-rtti -msse4.1 $UI_DEFS $UI_INC -c "$SRC/mayhem/harnesses/${name}_fuzzer.cpp" -o "$B/fuzz/h_$name.o"
  $CXX $FUZZ_CFLAGS $LIB_FUZZING_ENGINE "$B/fuzz/h_$name.o" "$B/fuzz/lsan_off.o" $ENGINE_LIBS -lm -o "$OUT/${name}_fuzzer"
  $CXX $FUZZ_CFLAGS "$B/fuzz/standalone_main.o" "$B/fuzz/h_$name.o" "$B/fuzz/lsan_off.o" $ENGINE_LIBS -lm -o "$OUT/${name}_fuzzer-standalone"
}
link_engine ui_document
link_engine particle_script
link_engine tokenizer
#     world_deserialize creates a headless Engine, which pulls more of engine_merged into the link:
#     mayhem/harnesses/engine_link_shims.cpp supplies the symbols no Linux TU provides (see there).
$CXX $FUZZ_CFLAGS $UI_RELAX -std=c++20 -fno-exceptions -fno-rtti -msse4.1 $UI_DEFS $UI_INC -I"$SRC/external/imgui" -c "$SRC/mayhem/harnesses/engine_link_shims.cpp" -o "$B/fuzz/engine_link_shims.o"
ENGINE_LIBS="$B/fuzz/engine_link_shims.o $ENGINE_LIBS" link_engine world_deserialize
#     anim_resource loads anim::Controller / PropertyAnimation resources on the same kind of headless
#     Engine (static plugin "animation"), with the same link shims.
ENGINE_LIBS="$B/fuzz/engine_link_shims.o $ENGINE_LIBS" link_engine anim_resource

# 3) Test suite with the project's normal flags: evox's own test runner, compiled exactly as
#    upstream's `external/evox/build.sh tests` does (-O0 -g -DEX_TESTS), except that
#    tests/main.cpp gets `-include cmath`: it calls fabs() without including <cmath>, which
#    libstdc++ under clang does not pull in transitively. Plus an OpenFBX known-answer checker.
T_C="-std=c11 -D_GNU_SOURCE -I$EVOX -I$SRC/src -O0 -g -DEX_TESTS $COVERAGE_FLAGS"
T_CXX="-std=c++20 -I$EVOX -I$SRC/src -O0 -g -DEX_TESTS $COVERAGE_FLAGS"
pids=()
for f in runtime debugger; do $CC $T_C -c "$EVOX/$f.c" -o "$B/test/evox_$f.o" & pids+=($!); done
for f in parser formatter compiler ir capi platform; do
  $CXX $T_CXX -c "$EVOX/$f.cpp" -o "$B/test/evox_$f.o" & pids+=($!)
done
$CXX $T_CXX -include cmath -c "$EVOX/tests/main.cpp" -o "$B/test/tests_main.o" & pids+=($!)
for p in "${pids[@]}"; do wait "$p"; done
$CXX $COVERAGE_FLAGS "$B/test/tests_main.o" "$B"/test/evox_*.o -lm -o "$OUT/evox_tests"
$CXX -std=c++20 -O1 $COVERAGE_FLAGS -I"$OFBX" -c "$OFBX/ofbx.cpp" -o "$B/test/ofbx.o"
$CC -O1 $COVERAGE_FLAGS -I"$OFBX" -c "$OFBX/libdeflate.c" -o "$B/test/libdeflate.o"
$CXX -std=c++20 -O1 $COVERAGE_FLAGS -I"$OFBX" "$SRC/mayhem/ofbx_check.cpp" "$B/test/ofbx.o" "$B/test/libdeflate.o" -lm -o "$OUT/ofbx_check"
echo "build.sh: done"
