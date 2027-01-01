#!/bin/bash

if [ $# -le 1 ]; then 
  echo "Usage/1: $0 <Debug|Release> <win64|linux64> [--with-tests]"
  exit 1
fi

if [ "Debug" != $1 ] && [ "Release" != $1 ]; then 
  echo "Usage/2: $0 <Debug|Release> <win64|linux64> [--with-tests]"
  exit 1
fi

if [ "win64" != $2 ] && [ "linux64" != $2 ]; then 
  echo "Usage/2: $0 <Debug|Release> <win64|linux64> [--with-tests]"
  exit 1
fi

# Only "joltc" is built by default (that is what gets installed). Pass --with-tests to also
# build BackendTest / FrontendTest / RingBufferMtTest.
WITH_TESTS=0
for arg in "$@"; do
    if [ "$arg" = "--with-tests" ]; then
        WITH_TESTS=1
    fi
done

basedir=$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )
joltc_basedir="$basedir"joltc
unity_package_output_basedir="$basedir"../UnityPackageOutput

# JOLTC_CMAKE_OUT_DIR moves the build tree off the host bind mount when building in the Linux
# Docker container (a named volume, see build_and_install_all.sh): that mount is slow for the
# many small object/header files. Unset = the normal in-tree cmakeout/<platform>.
cmakeprojdir=${JOLTC_CMAKE_OUT_DIR:-$basedir/cmakeout/$2}
mkdir -p $cmakeprojdir

MAXNJOBS=16
CORES=$(nproc 2>/dev/null || echo "${NUMBER_OF_PROCESSORS:-4}")
NJOBS=$(( CORES > MAXNJOBS ? MAXNJOBS : CORES ))

export BUILD_TYPE=$1 # for this session
if [ "linux64" == $2 ]; then
    # Both ${PROTOBUF_VERSION} and ${ABSEIL_VERSION} are exported by "<proj-root>/LinuxPbBuildDockerfile".
    export PB_INSTALL_DIR=/usr/protobuf-${PROTOBUF_VERSION}-${BUILD_TYPE} 
    export ABSEIL_INSTALL_DIR=/usr/abseil-${ABSEIL_VERSION}-${BUILD_TYPE} 
    echo "Exported envs PB_INSTALL_DIR=${PB_INSTALL_DIR}, ABSEIL_INSTALL_DIR=${ABSEIL_INSTALL_DIR}, CORES=${CORES}, NJOBS=${NJOBS}"
    # Exported to be used by "<proj-root>/JoltBindings/PbClasses.cmake".
fi

# ld.gold links this library noticeably faster than the default ld.bfd (4.6 s -> 3.5 s measured
# on linux64) and ships with binutils, so no extra package is needed in the image.
linker_flags_arg=
if [ "linux64" == $2 ] && command -v ld.gold >/dev/null 2>&1; then
    linker_flags_arg="-DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=gold"
fi

# Configure only when something configure-relevant changed; a configure costs ~4.4 s on the Linux
# Docker build and was otherwise repeated on every invocation. The key covers what decides which
# libraries get linked: build type (Debug/Release use different protobuf installs -- mixing them
# gives LNK2038 on Windows), the protobuf/abseil installs, the static/shared pb switch and the
# linker flag. Edits to CMakeLists.txt / *.cmake are picked up by CMake's own ZERO_CHECK during
# the build, and the *NpcReaction glob uses CONFIGURE_DEPENDS (see JoltBindingsBeforeTarget.cmake).
configure_key="$1|${USE_STATIC_PB:-}|${PB_INSTALL_DIR:-}|${ABSEIL_INSTALL_DIR:-}|${linker_flags_arg}"
configure_stamp="$cmakeprojdir/configure.stamp"
if [ ! -f "$cmakeprojdir/CMakeCache.txt" ] || [ "$(cat "$configure_stamp" 2>/dev/null)" != "$configure_key" ]; then
    echo "Configuring joltc (build type / protobuf env / linker flag changed, or first run)..."
    # This long "configuration" command is intentionally written to fit both "single-configuration" and "multi-configuration" build systems, within each some parameters might be ignored.
    cmake -S "$basedir" -B "$cmakeprojdir" -DCMAKE_UNITY_BUILD=ON -DCMAKE_UNITY_BUILD_BATCH_SIZE=8 -DCMAKE_CXX_STANDARD=17 -DCMAKE_CONFIGURATION_TYPES="Debug;Release;MinSizeRel;RelWithDebInfo" -DCMAKE_BUILD_TYPE=$1 $linker_flags_arg || exit 1
    printf '%s' "$configure_key" > "$configure_stamp"
fi
if [ "$WITH_TESTS" = "1" ]; then
    cmake --build $cmakeprojdir --config $1 -j $NJOBS || exit 1
else
    cmake --build $cmakeprojdir --config $1 --target joltc -j $NJOBS || exit 1
fi

# Installation. "cmake --install" re-checks every installed file on every run; there are ~350
# headers and on a mounted filesystem (the Linux Docker build) that costs ~7.5 s, although they
# only change when a .h/.inl changes. The header rules live in their own install component
# ("JoltcHeaders", see CMakeLists.txt) and are only run when needed; the other components are
# just the binary and its runtime dependencies, a handful of files.
header_dest="$basedir/../UnityPackageOutput/Runtime/Plugins/include"
pb_gen_dir="$cmakeprojdir/$1/pb_gen"
header_stamp="$cmakeprojdir/headers_installed.stamp"
header_count_file="$cmakeprojdir/headers_installed.count"

need_headers=0
if [ ! -f "$header_stamp" ]; then
    need_headers=1
elif [ -n "$(find "$basedir/joltc" "$basedir/../joltphysics_v5.3.0" "$pb_gen_dir" -type f \( -name '*.h' -o -name '*.inl' \) -newer "$header_stamp" -print -quit 2>/dev/null)" ]; then
    need_headers=1
elif [ "$basedir/CMakeLists.txt" -nt "$header_stamp" ]; then
    need_headers=1
elif [ ! -f "$header_count_file" ] || [ "$(find "$header_dest" -type f \( -name '*.h' -o -name '*.inl' \) 2>/dev/null | wc -l | tr -d ' \t\n')" != "$(tr -d ' \t\n' < "$header_count_file")" ]; then
    need_headers=1
fi

if [ $need_headers -eq 1 ]; then
    echo "Installing joltc + headers (headers changed since last install)..."
    cmake --install $cmakeprojdir --prefix=$unity_package_output_basedir --config $1 -j $NJOBS || exit 1
    touch "$header_stamp"
    find "$header_dest" -type f \( -name '*.h' -o -name '*.inl' \) | wc -l | tr -d ' \t\n' > "$header_count_file"
else
    echo "Headers unchanged, installing the binary only..."
    cmake --install $cmakeprojdir --prefix=$unity_package_output_basedir --config $1 --component Unspecified -j $NJOBS || exit 1
    cmake --install $cmakeprojdir --prefix=$unity_package_output_basedir --config $1 --component Dependencies -j $NJOBS || exit 1
fi

#if [ "linux64" == $2 ]; then
#    #####Ninja version#######################
#    cd $cmakeprojdir && \
#        cmake -B $1 -G Ninja -DCMAKE_UNITY_BUILD=ON -DCMAKE_UNITY_BUILD_BATCH_SIZE=8 -DCMAKE_CXX_STANDARD=17 -DCMAKE_BUILD_TYPE=$1 $basedir && \
#        cmake --build $1 --config $1 -j $NJOBS && \
#        cmake --install $1 --prefix=$unity_package_output_basedir --config $1 -j $NJOBS   
#    #########################################
#fi
