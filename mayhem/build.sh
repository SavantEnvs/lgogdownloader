#!/usr/bin/env bash
#
# mayhem/build.sh — build lgogdownloader's fuzz harnesses and its functional self-test.
#
# Upstream's CMake builds one executable (main.cpp + src/*.cpp). We run that real build twice:
#   build/fuzz  — with $SANITIZER_FLAGS + SanCov + DWARF 3; the harnesses link its src/*.o objects
#                 (everything except main.o, whose globals the harnesses define themselves)
#   build/test  — with the project's normal flags; mayhem/selftest links its src/*.o objects, and
#                 the lgogdownloader binary itself is exercised by test.sh (--version).
# Both build dirs live under build/, which upstream's .gitignore already ignores.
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

HARNESSES="fuzz_gamedetails_cache fuzz_zip_cd fuzz_zip_extract fuzz_galaxy_json fuzz_local_xml fuzz_blacklist fuzz_gamespecific_config"
LIBS="-lboost_filesystem -lboost_regex -lboost_program_options -lboost_date_time -lboost_iostreams \
      -lcurl -ljsoncpp -ltinyxml2 -lrhash -ltidy -lz -lpthread"
INCS="-I$SRC/include -I/usr/include/jsoncpp"
DEFS='-D_FILE_OFFSET_BITS=64 -DVERSION_NUMBER="mayhem" -DVERSION_STRING="LGOGDownloader mayhem" -DDEFAULT_USER_AGENT="LGOGDownloader/mayhem"'

objs() { find "$1/CMakeFiles/lgogdownloader.dir/src" -name '*.o' | sort; }

# 1) Sanitized + coverage-instrumented project build (the fuzzed code).
FUZZ_CXXFLAGS="$SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS"
cmake -S . -B build/fuzz -DCMAKE_BUILD_TYPE=None \
      -DCMAKE_C_FLAGS="$FUZZ_CXXFLAGS" -DCMAKE_CXX_FLAGS="$FUZZ_CXXFLAGS" \
      -DCMAKE_EXE_LINKER_FLAGS="$SANITIZER_FLAGS"
cmake --build build/fuzz -j"$MAYHEM_JOBS"
FUZZ_OBJS=$(objs build/fuzz)

# 2) Harnesses: libFuzzer binary + standalone reproducer each, LSan off.
mkdir -p build/harness
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o build/harness/lsan_off.o
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o build/harness/standalone_main.o
for h in $HARNESSES; do
  eval $CXX -std=c++17 $FUZZ_CXXFLAGS $INCS $DEFS -c "mayhem/harnesses/$h.cpp" -o "build/harness/$h.o"
  # shellcheck disable=SC2086
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "build/harness/$h.o" $FUZZ_OBJS \
       build/harness/lsan_off.o $LIBS -o "$SRC/$h"
  # shellcheck disable=SC2086
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "build/harness/$h.o" build/harness/standalone_main.o $FUZZ_OBJS \
       build/harness/lsan_off.o $LIBS -o "$SRC/$h-standalone"
done

# 3) Normal-flags build for the functional oracle: upstream's executable + the self-test.
cmake -S . -B build/test -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
      -DCMAKE_EXE_LINKER_FLAGS="$COVERAGE_FLAGS"
cmake --build build/test -j"$MAYHEM_JOBS"
# shellcheck disable=SC2086
eval $CXX -std=c++17 -O1 $COVERAGE_FLAGS $INCS $DEFS mayhem/selftest.cpp $(objs build/test) $LIBS \
     -o build/test/lgog_selftest
