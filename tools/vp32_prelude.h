// vp32_prelude.h - force-included before CvGameCoreDLLPCH.h for the clang-cl -m32 build.
// Only the typedefs the Firaxis headers use before the PCH defines them (byte/uint/wchar in CvGameCoreDLLPCH.h,
// dword in FireWorks/FFireTypes.h). FFastVector.h now includes FireWorks/FMemHooks.h itself (the x64 branch's fix),
// so the pool enum no longer has to be forced in here.
#pragma once
typedef unsigned char  byte;
typedef unsigned int   uint;
typedef wchar_t        wchar;
typedef unsigned long  dword;
