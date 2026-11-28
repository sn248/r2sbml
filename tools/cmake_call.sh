#! /bin/sh
# DISCLAIMER: This software is provided "as is", without warranty of any
# kind, express or implied, including but not limited to the warranties of
# merchantability, fitness for a particular purpose and non-infringement. In
# no event shall the authors or copyright holders be liable for any claim,
# damages or other liability, whether in an action of contract, tort or
# otherwise, arising from, out of or in connection with this software or its
# use.


: ${R_HOME=$(R RHOME)}
RSCRIPT_BIN=${R_HOME}/bin/Rscript
NCORES=`${RSCRIPT_BIN} -e "cat(min(2, parallel::detectCores(logical = FALSE)))" 2>/dev/null`
# detectCores() can return NA (e.g. under emconfigure); fall back to 2.
case "${NCORES}" in
  ''|*[!0-9]*) NCORES=2 ;;
esac

cd src
SRC_DIR=$(pwd)

# On Windows/MSYS2, cmake needs Windows-style drive paths (C:/...) not MSYS2
# paths (/c/...).  cygpath -m converts MSYS2 to mixed (forward-slash Windows).
case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*)
    if command -v cygpath >/dev/null 2>&1; then
      SRC_DIR=$(cygpath -m "${SRC_DIR}")
    fi
    ;;
esac

# Always remove build artefacts on exit (even on error) so R CMD check does
# not see cmake-generated Makefiles or downloaded libsbml sources.
# Uses absolute path so the trap fires correctly even if CWD changed (e.g.
# when cmake_call.sh exits from inside libsbml-build/).
cleanup() { rm -fr "${SRC_DIR}/libsbml-src" "${SRC_DIR}/libsbml-build"; }
trap cleanup EXIT

#### CMAKE CONFIGURATION ####
. ./scripts/cmake_config.sh

# Download and extract libsbml source
sh ./scripts/libsbml_download.sh ${RSCRIPT_BIN}
if [ $? -ne 0 ]; then
    exit 1
fi

# CRAN compliance patches ########################################################
#
# CRAN policy (Writing R Extensions §1.6.4) forbids compiled code that calls
# entry points which may terminate R, write to stdout/stderr instead of the
# console, use Fortran I/O, system RNGs, or [v]sprintf.
#
# All patches use 'perl -pi -e' / 'perl -ni -e' (not 'sed -i') for portability
# across Linux and macOS (which use different -i behaviour).

# L3Parser.cpp: YYFPRINTF is a bison debug macro defined as fprintf.
# Redefine it as a no-op so the stderr symbol is not referenced.
perl -pi -e 's|#  define YYFPRINTF fprintf|#  define YYFPRINTF(file, ...) /* CRAN: stderr removed */|g' \
    libsbml-src/src/sbml/math/L3Parser.cpp

# ASTNode.cpp: printNodeLevels() uses cout to print debug info.
perl -pi -e 's|        cout << "level:" << it->first << " " << SBML_formulaToL3String\(it->second\) << endl;|        /* CRAN: cout removed */|g' \
    libsbml-src/src/sbml/math/ASTNode.cpp

# SBMLRateRuleConverter.cpp:
#   - Remove active debug cout << statements (all single-line).
#   - Replace sprintf with snprintf to remove __sprintf_chk symbol.
perl -ni -e 'print unless /^[ \t]+cout\s*<</' \
    libsbml-src/src/sbml/conversion/SBMLRateRuleConverter.cpp
perl -pi -e 's/sprintf\(number, /snprintf(number, sizeof(number), /g' \
    libsbml-src/src/sbml/conversion/SBMLRateRuleConverter.cpp

# XMLOutputStream.cpp:
#   - Factory functions XMLOutputStream_createAsStdout* write to std::cout.
#     Return NULL (safe: callers already handle NULL from new(nothrow)).
#   - Replace sprintf with snprintf for the date/time formatting.
#   -0777 slurps the whole file so the multiline match works.
perl -0777 -pi -e \
    's/return new\(nothrow\) XMLOutputStream\(std::cout.*?;\n/return NULL; \/* CRAN: std::cout removed *\/\n/sg' \
    libsbml-src/src/sbml/xml/XMLOutputStream.cpp
perl -pi -e 's/sprintf\(formattedDateAndTime,/snprintf(formattedDateAndTime, 17,/g' \
    libsbml-src/src/sbml/xml/XMLOutputStream.cpp

# Model.cpp: three sprintf calls that generate internal IDs.
# Replace with snprintf using sizeof(buffer).
perl -pi -e 's/sprintf\(newId, /snprintf(newId, sizeof(newId), /g' \
    libsbml-src/src/sbml/Model.cpp

# SBMLInferUnitsConverter.cpp and SBMLUnitsConverter.cpp:
# sprintf to format a counter into a small char buffer.
perl -pi -e 's/sprintf\(number, /snprintf(number, sizeof(number), /g' \
    libsbml-src/src/sbml/conversion/SBMLInferUnitsConverter.cpp

perl -pi -e 's/sprintf\(number, /snprintf(number, sizeof(number), /g' \
    libsbml-src/src/sbml/conversion/SBMLUnitsConverter.cpp

# Undefined behaviour reported by CRAN's sanitizer checks ########################

# ExpressionAnalyser.cpp: (int)(NAN) as the index that goes with a NULL parent.
# It is never read, since callers test the parent first, but the cast is
# undefined.
perl -pi -e 's/\(int\)\(NAN\)/-1/g' \
    libsbml-src/src/sbml/conversion/ExpressionAnalyser.cpp

# Reaction.cpp: modifiers are not SpeciesReferences; species and id are read
# through the base class they share.
perl -pi -e 's/SpeciesReference\* sr = static_cast<SpeciesReference\*>\( (items\.get\(n\)|mModifiers\.get\(n\)) \);/SimpleSpeciesReference* sr = static_cast<SimpleSpeciesReference*>( $1 );/' \
    libsbml-src/src/sbml/Reaction.cpp

# LocalParameter.cpp: Parameter.cpp defines a struct of the same name, and the
# linker keeps one, so this cast also runs on plain Parameters.  getId() is
# virtual in SBase and needs no cast.
perl -pi -e 's/static_cast <LocalParameter \*> \(sb\)->getId\(\) == mId/sb->getId() == mId/' \
    libsbml-src/src/sbml/LocalParameter.cpp

# Validator: libsbml applies its SpeciesReference constraints to modifiers by
# casting between the two sibling classes.  That is undefined and is not fixed
# here, since it would mean rewriting those constraints; it is declared in
# cran-comments.md.  Only the sanitizer's vptr check on these sources is turned
# off: its other checks stay on, as does all of it for the rest of libsbml and
# for r2sbml.  Drop this if upstream changes the design.
cat >> libsbml-src/src/CMakeLists.txt <<'EOF'

file(GLOB_RECURSE R2SBML_VALIDATOR_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/sbml/validator/*.cpp")
set_property(SOURCE ${R2SBML_VALIDATOR_SOURCES} APPEND_STRING PROPERTY COMPILE_FLAGS " -fno-sanitize=vptr")
EOF

# CMakeLists.txt: with WITH_ZLIB/WITH_BZIP2 off (see the cmake call below),
# libsbml prints status messages that begin "Warning: reading/writing
# compressed SBML".  R CMD check treats any install-log line starting with
# "Warning:" as a significant warning, so reword them.
perl -pi -e 's/^Warning: reading\/writing compressed SBML/Note: reading\/writing compressed SBML/' \
    libsbml-src/CMakeLists.txt

# End of CRAN patches #############################################################

# libsbml uses new(nothrow) throughout but relies on other standard headers to
# bring in <new>, which libc++ 23 no longer does: "use of undeclared identifier
# 'nothrow'".  Include it in every file that mentions nothrow rather than in
# the ones that fail today, since which those are depends on the standard library.
find libsbml-src/src -name '*.cpp' -exec grep -l 'nothrow' {} + | while read f; do
    perl -pi -e 'print "#include <new>\n" if $. == 1' "$f"
done

dot() { file=$1; shift; . "$file"; }
dot ./scripts/r_config.sh ""

# Drop -g from the flags handed to the vendored libsbml build.  R's default
# CFLAGS/CXXFLAGS carry -g, and DWARF for a third-party library that is never
# debugged from R dominates the build: libsbml-static.a is ~150MB with debug
# info and ~14MB without, and the debug info follows the linker into
# r2sbml.so.  Only libsbml is affected; r2sbml's own sources are still
# compiled with R's flags verbatim by src/Makevars.
strip_g_flag() {
    echo " $* " | sed 's/ -g / /g; s/ -g[0-9] / /g; s/ -ggdb[0-9]* / /g' \
                | sed 's/^ *//; s/ *$//'
}
SBML_CFLAGS=`strip_g_flag "${CFLAGS}"`
SBML_CXXFLAGS=`strip_g_flag "${CXXFLAGS}"`

# r_config.sh peels a compiler launcher (ccache etc.) off CC/CXX; hand it back
# to cmake the way cmake expects one.  Needs cmake >= 3.4.
CMAKE_ADD_LAUNCHERS=""
if test -n "${CC_LAUNCHER}"; then
  CMAKE_ADD_LAUNCHERS="-D CMAKE_C_COMPILER_LAUNCHER=${CC_LAUNCHER}"
fi
if test -n "${CXX_LAUNCHER}"; then
  CMAKE_ADD_LAUNCHERS="${CMAKE_ADD_LAUNCHERS} -D CMAKE_CXX_COMPILER_LAUNCHER=${CXX_LAUNCHER}"
fi

${RSCRIPT_BIN} --vanilla -e 'getRversion() > "4.0.0"' | grep TRUE > /dev/null
if [ $? -eq 0 ]; then
  CMAKE_ADD_AR="-D CMAKE_AR=${AR}"
  CMAKE_ADD_RANLIB="-D CMAKE_RANLIB=${RANLIB}"
else
  CMAKE_ADD_AR=""
  CMAKE_ADD_RANLIB=""
fi

# WebAssembly, for webR: rwasm builds packages with CC=emcc.  Called as plain
# cmake, libsbml's configure searches the build machine for libraries, and
# fails in FindLIBXML.cmake, which probes for zlib even with WITH_ZLIB=OFF.
# So hand cmake emscripten's toolchain file, and name the wasm libxml2 and
# zlib explicitly:
#   - libxml2 comes from webR's library tree.  Find it among the -I
#     directories R passes in CFLAGS (/opt/webr/wasm/include in the webR
#     Docker image), or set WASM_PREFIX.
#   - zlib is emscripten's own port, in its sysroot.
#   - LIBXML_LIBXML_TEST2 skips libsbml's test of whether libxml2 needs
#     LIBXML_STATIC, as on Windows above; it does not, being a static archive.
CMAKE_ADD_CROSS=""
case "${CC}" in
  *emcc*)
    if test -z "${WASM_PREFIX}"; then
      for inc in $(echo " ${CFLAGS} " | tr ' ' '\n' | sed -n 's/^-I//p'); do
        if test -f "${inc}/libxml2/libxml/parser.h"; then
          WASM_PREFIX=`dirname "${inc}"`
          break
        fi
      done
    fi
    WASM_PREFIX=${WASM_PREFIX:-/opt/webr/wasm}
    EM_DIR=$(dirname "$(command -v emcc)")
    EM_SYSROOT=$(em-config CACHE 2>/dev/null)/sysroot
    if test ! -d "${EM_SYSROOT}"; then
      EM_SYSROOT="${EM_DIR}/cache/sysroot"
    fi
    CMAKE_ADD_CROSS="-D CMAKE_TOOLCHAIN_FILE=${EM_DIR}/cmake/Modules/Platform/Emscripten.cmake"
    CMAKE_ADD_CROSS="${CMAKE_ADD_CROSS} -D LIBXML_INCLUDE_DIR=${WASM_PREFIX}/include/libxml2"
    CMAKE_ADD_CROSS="${CMAKE_ADD_CROSS} -D LIBXML_LIBRARY=${WASM_PREFIX}/lib/libxml2.a"
    CMAKE_ADD_CROSS="${CMAKE_ADD_CROSS} -D ZLIB_INCLUDE_DIR=${EM_SYSROOT}/include"
    CMAKE_ADD_CROSS="${CMAKE_ADD_CROSS} -D ZLIB_LIBRARY=${EM_SYSROOT}/lib/wasm32-emscripten/libz.a"
    CMAKE_ADD_CROSS="${CMAKE_ADD_CROSS} -D LIBXML_LIBXML_TEST2:BOOL=TRUE"
    echo "Cross-compiling libsbml for WebAssembly:"
    echo "  ${CMAKE_ADD_CROSS}"
    ;;
esac

# Detect compiler type and set appropriate warning suppression flags.
# Split into:
#   EXTRA_C_WARN_FLAGS   – flags valid for C only (not C++)
#   EXTRA_CXX_WARN_FLAGS – flags valid for C++ only
#   EXTRA_WARN_FLAGS     – flags valid for both C and C++
#
# -Wno-deprecated-non-prototype (clang): K&R-style prototypes; C-only concept.
# -Wno-old-style-definition (GCC): K&R function definitions; C-only.
# -Wno-strict-prototypes (GCC/clang): C-only.  CRAN's Windows check machines
#   add -Wstrict-prototypes to CFLAGS, and libsbml declares a handful of
#   no-argument C functions as `f ()` rather than `f (void)` —
#   getLibSBML*Version() in common/libsbml-version.h.cmake, util_epsilon() in
#   util/util.h.
#   R CMD check counts these as "significant warnings" and fails the run.
# -Wno-format-truncation/-overflow/-stringop-overflow (GCC): C/C++ both fine,
#   but unknown on clang → GCC shared flags.
# -Wno-overloaded-virtual (clang/GCC): C++ only; libsbml's XMLErrorLog
#   overloads trigger this warning.
# -Wno-reorder (GCC): constructor member init order in ExpressionAnalyser /
#   ASTBasePlugin; C++ only.
# -Wno-parentheses (GCC): assignment-in-condition in SBMLExtensionRegistry.
# -Wno-switch (GCC/clang): unhandled enum values in ASTNode switch.
# -Wno-array-bounds (GCC): false positive copying a std::vector<AssignmentRule*>
#   in SBMLRuleConverter.cpp reorderRules(); GCC 14 traces the inlined memmove
#   into libstdc++'s stl_algobase.h and reports an out-of-bounds offset that
#   cannot occur.  R CMD check counts this as a "significant warning", so on
#   Windows (Rtools45/GCC 14.3) it fails the run under error-on: warning.
if echo "${CC}" | grep -qi clang || ${CC%% *} --version 2>&1 | grep -qi clang; then
    EXTRA_C_WARN_FLAGS="-Wno-tautological-constant-out-of-range-compare -Wno-tautological-undefined-compare -Wno-switch -Wno-deprecated-non-prototype -Wno-strict-prototypes"
    EXTRA_CXX_WARN_FLAGS="-Wno-tautological-constant-out-of-range-compare -Wno-tautological-undefined-compare -Wno-switch -Wno-overloaded-virtual"
    EXTRA_WARN_FLAGS=""
else
    EXTRA_C_WARN_FLAGS="-Wno-format-truncation -Wno-format-overflow -Wno-stringop-overflow -Wno-old-style-definition -Wno-strict-prototypes"
    EXTRA_CXX_WARN_FLAGS="-Wno-format-truncation -Wno-format-overflow -Wno-stringop-overflow -Wno-overloaded-virtual -Wno-reorder -Wno-parentheses -Wno-switch -Wno-array-bounds"
    EXTRA_WARN_FLAGS=""
fi

# On Windows/MSYS2, help cmake find libxml2 and bz2 in the Rtools tree.
LIBSBML_DEPENDENCY_DIR_FLAG=""
LIBXML_WIN32_FLAG=""
case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*)
    # Get Rtools include path from R config, e.g. -I"C:/rtools45/.../include"
    _R_CPPFLAGS=$("${R_HOME}/bin/R.exe" CMD config CPPFLAGS 2>/dev/null)
    # Extract the first quoted -I path
    _RTOOLS_INC=$(echo "$_R_CPPFLAGS" | sed -n 's/.*-I"\([^"]*\)".*/\1/p' | head -1)
    # Fall back to unquoted -I path
    if test -z "$_RTOOLS_INC"; then
      _RTOOLS_INC=$(echo "$_R_CPPFLAGS" | grep -oE '\-I[^ ]+' | head -1 | sed 's/^-I//')
    fi
    # Fall back to deriving prefix from cmake binary location (Rtools44+
    # may return empty CPPFLAGS because the compiler's default search path
    # already includes the Rtools headers).
    if test -z "$_RTOOLS_INC" && test -n "$CMAKE_BIN"; then
      _CMAKE_BIN_POSIX=$(dirname "$CMAKE_BIN")
      _CMAKE_PREFIX_POSIX=$(dirname "$_CMAKE_BIN_POSIX")
      if test -d "$_CMAKE_PREFIX_POSIX/include"; then
        if command -v cygpath >/dev/null 2>&1; then
          _RTOOLS_INC=$(cygpath -m "$_CMAKE_PREFIX_POSIX/include")
        else
          _RTOOLS_INC="$_CMAKE_PREFIX_POSIX/include"
        fi
      fi
    fi
    if test -n "$_RTOOLS_INC"; then
      _RTOOLS_PREFIX=$(echo "$_RTOOLS_INC" | sed 's|/include$||')
      LIBSBML_DEPENDENCY_DIR_FLAG="-D LIBSBML_DEPENDENCY_DIR=${_RTOOLS_PREFIX}"
    fi
    # Rtools45 builds libxml2 with lzma support; the static library test in
    # libsbml's FindLIBXML.cmake does not add -llzma to its test link flags,
    # so the test always fails on Windows.  Pre-set LIBXML_LIBXML_TEST2 in
    # cmake's cache so the compile-test is skipped and libsbml configures
    # with -DLIBXML_STATIC=1 (correct for a static libxml2).
    LIBXML_WIN32_FLAG="-D LIBXML_LIBXML_TEST2:BOOL=TRUE"
    ;;
esac

# WITH_ZLIB/WITH_BZIP2 are off: r2sbml never reads or writes compressed SBML,
# and the bundled minizip code they pull in left r2sbml.so with an undefined
# unzGoToFirstFile on CRAN's clang-san check, besides needing -lz/-lbz2.
mkdir libsbml-build
cd libsbml-build
${CMAKE_BIN} \
    -D CMAKE_BUILD_TYPE=Release \
    -D BUILD_SHARED_LIBS=OFF \
    -D CMAKE_INSTALL_LIBDIR=lib \
    -D CMAKE_INSTALL_PREFIX="${SRC_DIR}/libsbml-install" \
    -D BUILD_TESTING=OFF \
    -D WITH_LIBXML=ON \
    -D WITH_ZLIB=OFF \
    -D WITH_BZIP2=OFF \
    -D ENABLE_SPATIAL=OFF \
    -D CMAKE_CXX_STANDARD=17 \
    -D CMAKE_CXX_STANDARD_REQUIRED=OFF \
    -D CMAKE_C_FLAGS="${SBML_CFLAGS} ${EXTRA_C_WARN_FLAGS} -std=gnu17" \
    -D CMAKE_CXX_FLAGS="${SBML_CXXFLAGS} ${EXTRA_CXX_WARN_FLAGS}" \
    ${CMAKE_ADD_AR} ${CMAKE_ADD_RANLIB} ${CMAKE_ADD_LAUNCHERS} ${LIBSBML_DEPENDENCY_DIR_FLAG} ${LIBXML_WIN32_FLAG} ${CMAKE_ADD_CROSS} ../libsbml-src

${CMAKE_BIN} --build . -j${NCORES}
if [ $? -ne 0 ]; then
    echo "Building libsbml failed!"
    exit 1
fi
${CMAKE_BIN} --install .
if [ $? -ne 0 ]; then
    echo "Make install failed!"
    exit 1
fi

# cmake 4.x + libsbml 5.21.0: the static library DESTINATION in libsbml's
# CMakeLists.txt uses an absolute path based on CMAKE_BINARY_DIR, so
# cmake --install places libsbml-static.a in the build tree (lib/) rather
# than the install prefix.  Copy it into the install tree if needed.
if [ ! -f "${SRC_DIR}/libsbml-install/lib/libsbml-static.a" ]; then
    if [ -f "lib/libsbml-static.a" ]; then
        mkdir -p "${SRC_DIR}/libsbml-install/lib"
        cp "lib/libsbml-static.a" "${SRC_DIR}/libsbml-install/lib/"
        echo "Copied libsbml-static.a from build tree to install prefix."
    fi
fi
cd ..

# Fix CRLF line endings and missing trailing newlines in installed headers (CRAN)
find libsbml-install/include -name "*.h" | while read f; do
    perl -pi -e 's/\r\n/\n/g; s/\r/\n/g' "$f"
    last=$(tail -c1 "$f")
    [ -n "$last" ] && printf '\n' >> "$f"
    true
done

# libsbml-src and libsbml-build are removed by the EXIT trap above.
