# OpenSpeedy Core Acceleration Algorithm

This document explains the technical implementation of the speed acceleration logic found in `speedpatch.cpp`.

## Overview

OpenSpeedy works by injecting a DLL (`speedpatch.dll`) into the target process. This DLL performs API Hooking on standard Windows time-related functions. The core principle is **Time Dilation**: intercepting time queries and returning a modified time value based on a speed factor.

## Core Logic

The acceleration is achieved through two main mechanisms:

### 1. Sleeping Faster (Frequency Boost)

For functions that suspend execution (like `Sleep`), OpenSpeedy divides the requested wait time by the speed factor.

**Target Functions:**
- `Sleep`
- `SetTimer`

**Implementation:**
```cpp
// speedpatch.cpp

// Example: Sleep Hook
VOID WINAPI DetourSleep(DWORD dwMilliseconds)
{
    std::shared_lock<std::shared_mutex> lock(mutex);
    // If factor is 2.0, Sleep(1000) becomes Sleep(500)
    pfnKernelSleep(dwMilliseconds / SpeedFactor());
}
```

### 2. Time Distortion (Rate Limit Bypass)

For functions that query system time (like `GetTickCount`), OpenSpeedy calculates a "Virtual Time".

**Target Functions:**
- `GetTickCount` / `GetTickCount64`
- `timeGetTime`
- `QueryPerformanceCounter`
- `GetSystemTimeAsFileTime`

**The Formula:**
$$ T_{virtual} = T_{base\_virtual} + (T_{real} - T_{base\_real}) \times Factor $$

Where:
- $T_{real}$: Current real system time.
- $T_{base\_real}$: Real system time when the speed factor was last changed.
- $T_{base\_virtual}$: Virtual time when the speed factor was last changed.
- $Factor$: Current speed multiplier.

**Implementation:**
```cpp
// speedpatch.cpp

// Example: GetTickCount Hook
DWORD WINAPI DetourGetTickCount(VOID)
{
    std::shared_lock<std::shared_mutex> lock(mutex);
    
    // 1. Check if speed factor changed, update baselines if needed
    if (pre_factor != SpeedFactor())
    {
        pre_factor = SpeedFactor();
        shouldUpdateAll(); // Flags to re-capture baselines on next call
    }

    // 2. Capture baselines (Anchor points)
    bool expected = true;
    if (shouldUpdateGetTickCount.compare_exchange_weak(expected, false))
    {
        baselineKernelGetTickCount = prevcallKernelGetTickCount;
        baselineDetourGetTickCount = prevcallDetourGetTickCount;
    }

    // 3. Get real time
    DWORD now = pfnKernelGetTickCount();
    prevcallKernelGetTickCount = now;

    // 4. Calculate virtual time
    // Delta = Real Time Elapsed * Speed Factor
    DWORD delta = SpeedFactor() * (now - baselineKernelGetTickCount);
    
    // Result = Previous Virtual Base + Delta
    prevcallDetourGetTickCount = baselineDetourGetTickCount + delta;
    return baselineDetourGetTickCount + delta;
}
```

## Handling Speed Changes

When the user changes the speed factor (e.g., from 1.0x to 2.0x), the system must "re-anchor" the time to prevent jumps.

1.  The `ChangeSpeed` function updates the atomic `factor`.
2.  The next time a hooked function is called, it detects `pre_factor != SpeedFactor()`.
3.  It triggers `shouldUpdateAll()`.
4.  The function captures the *current* Real Time and *current* Virtual Time as the new Baselines ($T_{base\_real}$ and $T_{base\_virtual}$).
5.  Future time calculations use these new baselines with the new factor.

## Network Acceleration Effect

This algorithm indirectly accelerates network downloads by:
1.  **Reducing Wait Times**: `Sleep` hooks make the client send requests more frequently.
2.  **Confusing Rate Limiters**: `GetTickCount` hooks make the client perceive a lower download speed (Bytes / VirtualTime), causing it to request more data to compensate.
