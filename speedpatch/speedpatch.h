#ifndef SPEEDPATCH_H
#define SPEEDPATCH_H
#ifdef _WIN32
#include <windows.h>
#else
#define SPEEDPATCH_API __attribute__((visibility("default")))
#endif

#ifdef _WIN32
#if defined(SPEEDPATCH_LIBRARY)
#define SPEEDPATCH_API __declspec(dllexport)
#else
#define SPEEDPATCH_API __declspec(dllimport)
#endif
#endif

extern "C"
{
    SPEEDPATCH_API void ChangeSpeed(double factor_);
#ifdef _WIN32
    SPEEDPATCH_API LRESULT CALLBACK HookProc(int nCode,
                                             WPARAM wParam,
                                             LPARAM lParam);
#endif
}

#endif  // SPEEDPATCH_H
