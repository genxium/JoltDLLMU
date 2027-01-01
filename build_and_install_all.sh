#!/bin/bash

if [ $# -le 0 ]; then 
  echo "Usage/1: $0 <Debug|Release> [Linux|LinuxDynamicPb] [--with-tests]"
  exit 1
fi

BUILD_TYPE_LOWERCASE=
if [ "Debug" != $1 ] && [ "Release" != $1 ]; then 
  echo "Usage/2: $0 <Debug|Release> [Linux|LinuxDynamicPb] [--with-tests]"
  exit 1
fi

if [[ "Debug" == $1 ]]; then
    BUILD_TYPE_LOWERCASE="debug"
else
    BUILD_TYPE_LOWERCASE="release"
fi

# $2 is the optional platform; --with-tests may come before or after it (or alone after the build
# type). Normalize so the rest of the script keeps using $2 for the platform.
with_tests_arg=
platform_arg=
for arg in "$@"; do
    case "$arg" in
        --with-tests) with_tests_arg="--with-tests" ;;
        Linux|LinuxDynamicPb) platform_arg="$arg" ;;
        Debug|Release) ;;
        *) echo "Usage/3: $0 <Debug|Release> [Linux|LinuxDynamicPb] [--with-tests]"; exit 1 ;;
    esac
done
set -- "$1" "$platform_arg"

if [ ! -z $2 ] && [ "Linux" != $2 ] && [ "LinuxDynamicPb" != $2 ]; then 
  echo "Usage/3: $0 <Debug|Release> [Linux|LinuxDynamicPb] [--with-tests]"
  exit 1
fi

basedir=$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )
JoltBindings_basedir="$basedir"/JoltBindings
unity_package_output_basedir="$basedir"/UnityPackageOutput

echo "Writing PbConsts for generic import..."
source $basedir/install_protoc_and_prepare_envs.sh $1 # For "protoc.exe"

# The host-side C# stage (protoc -> SerializableData.cs, PbConstsWriter, joltphysics.dll) costs
# ~3.6 s and rewrites files in UnityPackageOutput, so skip it when none of its inputs changed.
# The stamp lives in obj/, which clean_all_build_install.sh deletes along with the stage outputs.
cs_stage_stamp="$JoltBindings_basedir/obj/host_cs_stage.stamp"
cs_stage_needed=0
if [ ! -f "$cs_stage_stamp" ] \
   || [ ! -f "$unity_package_output_basedir/Runtime/joltphy.dll" ] \
   || [ ! -f "$unity_package_output_basedir/Runtime/Plugins/ConfigConsts.pb" ] \
   || [ ! -f "$unity_package_output_basedir/Runtime/Plugins/PrimitiveConsts.pb" ] \
   || [ ! -f "$JoltBindings_basedir/SerializableData.cs" ]; then
    cs_stage_needed=1
elif [ "$JoltBindings_basedir/serializable_data.proto" -nt "$cs_stage_stamp" ] \
   || [ "$JoltBindings_basedir/joltphy.csproj" -nt "$cs_stage_stamp" ] \
   || [ "$JoltBindings_basedir/Directory.Build.props" -nt "$cs_stage_stamp" ] \
   || [ "$basedir/PbConstsWriter/PbConstsWriter.csproj" -nt "$cs_stage_stamp" ] \
   || [ -n "$(find "$JoltBindings_basedir" "$basedir/PbConstsWriter" -type f -name '*.cs' -not -path '*/bin/*' -not -path '*/obj/*' -newer "$cs_stage_stamp" -print -quit 2>/dev/null)" ]; then
    cs_stage_needed=1
fi

if [ $cs_stage_needed -eq 1 ]; then
    cd $JoltBindings_basedir && protoc -I=$JoltBindings_basedir --csharp_out=$JoltBindings_basedir serializable_data.proto
    cd $basedir/PbConstsWriter && dotnet build -c $1 && dotnet run --environment UNITY_RT_PLUGINS_OUTPATH=$unity_package_output_basedir/Runtime/Plugins -c $1
    echo "Written PbConsts for generic import"
    echo "Building joltphysics.dll for CSharp bindings..."
    cd $JoltBindings_basedir && dotnet build -c $1
    echo "Built joltphysics.dll for CSharp bindings"
    mkdir -p "$(dirname "$cs_stage_stamp")"
    touch "$cs_stage_stamp"
else
    echo "Host C# stage up to date (protoc / PbConstsWriter / joltphysics.dll skipped)"
fi

clibname="joltc"

reusing_id=
reusing_cmake_base_image_id=joltc-cmake-base
shared_lib_switch=
pos_indep_switch=
use_static_pb_value=
if [ ! -z $2 ]; then 
    if [ "Linux" == $2 ] || [ "LinuxDynamicPb" == $2 ]; then 
        reusing_cmake_base_image_id=joltc-cmake-base

        if [[ "Linux" == $2 ]]; then
            shared_lib_switch=OFF
            pos_indep_switch=ON
            reusing_id=joltc-linux-builder
            use_static_pb_value=true
        elif [[ "LinuxDynamicPb" == $2 ]]; then
            shared_lib_switch=ON
            pos_indep_switch=OFF
            reusing_id=joltc-linux-builder-dynamic-pb
            use_static_pb_value=false
        else 
            use_static_pb_value=true
        fi
    else 
        use_static_pb_value=true
    fi
else 
    use_static_pb_value=true
fi


if [ -z ${reusing_id} ]; then
    echo "Building ${clibname} with JoltPhysics engine, use_static_pb_value=${use_static_pb_value}..."
    USE_STATIC_PB=${use_static_pb_value} $JoltBindings_basedir/build_and_install_joltc.sh $1 win64 $with_tests_arg
else
    echo "Building ${clibname} with JoltPhysics engine, use_static_pb_value=${use_static_pb_value}, reusing_id=${reusing_id}, shared_lib_switch=${shared_lib_switch}, pos_indep_switch=${pos_indep_switch}..."
    if [ -z "$(docker images -q ${reusing_id} 2> /dev/null)" ]; then
        if [ -z "$(docker images -q ${reusing_cmake_base_image_id} 2> /dev/null)" ]; then
            docker build -f $basedir/LinuxWithCMakeDockerfile -t ${reusing_cmake_base_image_id} .
        fi
        docker build --build-arg BUILD_TYPE=$1 --build-arg SHARED_LIBS_SWITCH=${shared_lib_switch} --build-arg POS_INDEP_SWITCH=${pos_indep_switch} -f $basedir/LinuxPbBuildDockerfile -t ${reusing_id} .
    fi
    # Build tree in a named volume, not on the /app bind mount: the mount is slow for the many
    # small object/header files. The volume persists between runs (incremental builds still work).
    docker run -it --rm --mount type=bind,src=$basedir/,dst=/app \
        --mount type=volume,source=joltc-linux64-cmakeout,target=/tmp/joltc-cmakeout \
        -e JOLTC_CMAKE_OUT_DIR=/tmp/joltc-cmakeout \
        ${reusing_id} bash -c "cd JoltBindings && USE_STATIC_PB=${use_static_pb_value} ./build_and_install_joltc.sh $1 linux64 $with_tests_arg"
fi

echo "Built $clibname with JoltPhysics engine"
