#!/bin/bash

basedir=$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )
JoltBindings_basedir="$basedir"/JoltBindings
rm -rf $JoltBindings_basedir/cmakeout
rm -rf $JoltBindings_basedir/joltc/*.pb.*
rm -rf $JoltBindings_basedir/obj
rm -rf $JoltBindings_basedir/bin

UnityPackageOutputPath=$basedir/UnityPackageOutput
echo "UnityPackageOutputPath=${UnityPackageOutputPath}"

# *.meta files
rm -rf $UnityPackageOutputPath/*.meta
rm -rf $UnityPackageOutputPath/Runtime/*.meta
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.meta

# Dotnet/CShapr part
rm -rf $UnityPackageOutputPath/Runtime/*.dll
rm -rf $UnityPackageOutputPath/Runtime/*.lib
rm -rf $UnityPackageOutputPath/Runtime/*.pdb

# Native part
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.h
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.pb
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.gliffy
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.inl
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.dll 
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.so 
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.so.* 
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.a 
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.a.* 
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.dylib 
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.pdb 
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.lib 
rm -rf $UnityPackageOutputPath/Runtime/Plugins/*.exp 

# Delete header hierarchy
rm -rf $UnityPackageOutputPath/Runtime/Plugins/include/*
echo "" > $UnityPackageOutputPath/Runtime/Plugins/include/.keep

# Managed part
rm -rf $UnityPackageOutputPath/Runtime/*.cs 

# Also delete "cmakeout" for "LibExportImportCppTest"  
LibExportImportCppTestName=LibExportImportCppTest
rm -rf $basedir/$LibExportImportCppTestName/cmakeout 

# In-source CMake configure output: what a bare "cmake" run inside this folder leaves behind
# (see the matching ignore rules in this folder's ".gitignore"). It is never an input to
# "build_and_install_joltc.sh", which builds under "JoltBindings/cmakeout/<platform>".
rm -rf "$basedir/CMakeCache.txt"
rm -rf "$basedir/CMakeFiles"
rm -rf "$basedir/cmake_install.cmake"
rm -rf "$basedir"/*.vcxproj "$basedir"/*.vcxproj.filters "$basedir"/*.dir
rm -rf "$basedir"/*.slnx
rm -rf "$basedir/Release" "$basedir/Debug" "$basedir/MinSizeRel" "$basedir/RelWithDebInfo"
rm -rf "$basedir/pb_gen" "$basedir/x64"

# The Linux Docker build keeps its build tree in a named volume instead of cmakeout/linux64
# (see build_and_install_all.sh); remove it too when docker is reachable.
docker volume rm joltc-linux64-cmakeout >/dev/null 2>&1 || true
