# Toolchain file: clang-cl -m32 + lld-link against the vendored VC9 headers and libraries (msvcr90); no VS 2008
# install. Used by ipc/build.py, which passes that environment first. Owner: epic 1200 coordinator.
set(CMAKE_SYSTEM_NAME Windows)
set(C5_LLVM_BIN "D:/Tools/LLVM/bin")
if(DEFINED ENV{VP_LLVM_BIN})
    file(TO_CMAKE_PATH "$ENV{VP_LLVM_BIN}" C5_LLVM_BIN)
endif()
set(CMAKE_CXX_COMPILER "${C5_LLVM_BIN}/clang-cl.exe")
set(CMAKE_LINKER "${C5_LLVM_BIN}/lld-link.exe" CACHE FILEPATH "")
set(CMAKE_AR "${C5_LLVM_BIN}/llvm-lib.exe" CACHE FILEPATH "")
set(CMAKE_CXX_FLAGS_INIT "-m32 /clang:-fms-compatibility-version=15.00 /D_USE_DECLSPECS_FOR_SAL=1")
# clang-cl in the VC9 environment reports _MSC_VER 1500, as in the DLL's own build, and CMake then adds
# /INCREMENTAL:YES to Debug links, which lld-link rejects. The compiler check runs in Release; the top-level
# CMakeLists.txt rewrites the flag for the project's own Debug builds.
set(CMAKE_TRY_COMPILE_CONFIGURATION Release)
# Manifests: CMake embeds the linker's manifest (msvcr90 is a side-by-side assembly) with mt.exe -outputresource,
# which llvm-mt does not implement. Use the Windows SDK 10/11 mt.exe (SP64_MT names one).
if(DEFINED ENV{SP64_MT})
    set(CMAKE_MT "$ENV{SP64_MT}" CACHE FILEPATH "")
else()
    file(GLOB C5_MT_CANDIDATES
         "C:/Program Files (x86)/Windows Kits/10/bin/*/x86/mt.exe"
         "C:/Program Files (x86)/Windows Kits/11/bin/*/x86/mt.exe")
    if(C5_MT_CANDIDATES)
        list(SORT C5_MT_CANDIDATES)
        list(GET C5_MT_CANDIDATES -1 C5_SDK_MT)
        set(CMAKE_MT "${C5_SDK_MT}" CACHE FILEPATH "")
    endif()
endif()
