// The float -> 64-bit integer helper the closed 32-bit libraries' objects call.
//
// CvWorldBuilderMapWin32.lib was built by MSVC 2013, whose code generation calls __ftol3 (a single float in xmm0 to an
// int64 in edx:eax). The helper lives in the VS 2013 CRT, which a clang-cl build does not link; without it the 32-bit
// link stops at "unresolved external symbol __ftol3". The definition is clang's own replacement (the fork's clang.cpp,
// which the same DLL builds use), so the closed 32-bit build needs neither VS 2008 nor VS 2013: the linker is the
// VS 2022 one, the headers and libraries are the vendored VC9/6.0A tree. __ltod3 is not defined here: clang already
// emits it into CvGameCoreUtils.obj (a second definition would be LNK2005).
extern "C" {
    /// Convert a single precision floating point input as `xmm0` to an
    /// int64 with the low 32-bits in `eax` and high 32-bits in `edx`.
    __attribute__((naked)) void _ftol3() {
        __asm__(".intel_syntax\n"
            "sub     esp, 12\n"
            "movss   dword ptr[esp], xmm0\n"
            "fld     dword ptr[esp]\n"
            "fisttp  qword ptr[esp]\n"
            "mov     eax, dword ptr[esp]\n"
            "mov     edx, dword ptr[esp + 4]\n"
            "add     esp, 12\n"
            "ret\n"
        );
    }
}
