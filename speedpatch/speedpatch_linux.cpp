#include "speedpatch.h"
#include <dlfcn.h>
#include <time.h>
#include <sys/time.h>
#include <unistd.h>
#include <atomic>
#include <mutex>
#include <stdio.h>

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>

// Global speed factor pointer
static double* shared_factor = nullptr;
static double local_factor = 1.0;

static double get_factor() {
    if (shared_factor) return *shared_factor;
    return local_factor;
}

// Original function pointers
typedef int (*clock_gettime_t)(clockid_t, struct timespec *);
typedef int (*gettimeofday_t)(struct timeval *, void *);
typedef int (*usleep_t)(useconds_t);
typedef unsigned int (*sleep_t)(unsigned int);
typedef int (*nanosleep_t)(const struct timespec *, struct timespec *);

static clock_gettime_t real_clock_gettime = NULL;
static gettimeofday_t real_gettimeofday = NULL;
static usleep_t real_usleep = NULL;
static sleep_t real_sleep = NULL;
static nanosleep_t real_nanosleep = NULL;

// Initialization
static void init_hooks() {
    if (!real_clock_gettime) real_clock_gettime = (clock_gettime_t)dlsym(RTLD_NEXT, "clock_gettime");
    if (!real_gettimeofday) real_gettimeofday = (gettimeofday_t)dlsym(RTLD_NEXT, "gettimeofday");
    if (!real_usleep) real_usleep = (usleep_t)dlsym(RTLD_NEXT, "usleep");
    if (!real_sleep) real_sleep = (sleep_t)dlsym(RTLD_NEXT, "sleep");
    if (!real_nanosleep) real_nanosleep = (nanosleep_t)dlsym(RTLD_NEXT, "nanosleep");

    if (!shared_factor) {
        int fd = shm_open("/openspeedy_speed_factor", O_RDONLY, 0666);
        if (fd != -1) {
            void* ptr = mmap(0, sizeof(double), PROT_READ, MAP_SHARED, fd, 0);
            if (ptr != MAP_FAILED) {
                shared_factor = (double*)ptr;
            }
            close(fd); // mmap keeps it open
        }
    }
}

// Helper for time dilation
// We need to maintain a "virtual time" that advances at speed * real_time_delta
struct TimeBase {
    struct timespec real_start;
    struct timespec virtual_start;
    double last_factor;
};

static TimeBase tb_monotonic = {{0,0}, {0,0}, 1.0};
static TimeBase tb_realtime = {{0,0}, {0,0}, 1.0};
static std::mutex time_mutex;
static bool initialized = false;

static void update_timebase(TimeBase &tb, struct timespec current_real) {
    if (!initialized) {
        tb.real_start = current_real;
        tb.virtual_start = current_real;
        tb.last_factor = get_factor();
        return;
    }
    
    double current_factor = get_factor();
    if (current_factor != tb.last_factor) {
        // Factor changed, update virtual start to be "now" in virtual time
        // Virtual_New_Start = Virtual_Old_Start + Old_Factor * (Real_Now - Real_Old_Start)
        long long diff_sec = current_real.tv_sec - tb.real_start.tv_sec;
        long long diff_nsec = current_real.tv_nsec - tb.real_start.tv_nsec;
        double delta_real_sec = diff_sec + diff_nsec / 1e9;
        
        double delta_virtual_sec = delta_real_sec * tb.last_factor;
        
        long long v_sec_add = (long long)delta_virtual_sec;
        long long v_nsec_add = (long long)((delta_virtual_sec - v_sec_add) * 1e9);
        
        tb.virtual_start.tv_sec += v_sec_add;
        tb.virtual_start.tv_nsec += v_nsec_add;
        if (tb.virtual_start.tv_nsec >= 1000000000) {
            tb.virtual_start.tv_sec++;
            tb.virtual_start.tv_nsec -= 1000000000;
        }
        
        tb.real_start = current_real;
        tb.last_factor = current_factor;
    }
}

static void calculate_virtual_time(TimeBase &tb, struct timespec current_real, struct timespec *result) {
    std::lock_guard<std::mutex> lock(time_mutex);
    update_timebase(tb, current_real);
    
    long long diff_sec = current_real.tv_sec - tb.real_start.tv_sec;
    long long diff_nsec = current_real.tv_nsec - tb.real_start.tv_nsec;
    double delta_real_sec = diff_sec + diff_nsec / 1e9;
    
    double delta_virtual_sec = delta_real_sec * tb.last_factor;
    
    long long v_sec_add = (long long)delta_virtual_sec;
    long long v_nsec_add = (long long)((delta_virtual_sec - v_sec_add) * 1e9);
    
    result->tv_sec = tb.virtual_start.tv_sec + v_sec_add;
    result->tv_nsec = tb.virtual_start.tv_nsec + v_nsec_add;
    if (result->tv_nsec >= 1000000000) {
        result->tv_sec++;
        result->tv_nsec -= 1000000000;
    }
}

// Hook implementations

extern "C" int clock_gettime(clockid_t clk_id, struct timespec *tp) {
    init_hooks();
    int ret = real_clock_gettime(clk_id, tp);
    if (ret != 0) return ret;
    
    if (clk_id == CLOCK_MONOTONIC || clk_id == CLOCK_MONOTONIC_RAW || clk_id == CLOCK_MONOTONIC_COARSE) {
        if (!initialized) {
            std::lock_guard<std::mutex> lock(time_mutex);
            if (!initialized) {
                tb_monotonic.real_start = *tp;
                tb_monotonic.virtual_start = *tp;
                tb_monotonic.last_factor = get_factor();
                
                // Also init realtime base if possible
                struct timespec rt;
                real_clock_gettime(CLOCK_REALTIME, &rt);
                tb_realtime.real_start = rt;
                tb_realtime.virtual_start = rt;
                tb_realtime.last_factor = get_factor();
                
                initialized = true;
            }
        }
        calculate_virtual_time(tb_monotonic, *tp, tp);
    } else if (clk_id == CLOCK_REALTIME || clk_id == CLOCK_REALTIME_COARSE) {
        if (initialized) {
             calculate_virtual_time(tb_realtime, *tp, tp);
        }
    }
    
    return ret;
}

extern "C" int gettimeofday(struct timeval *tv, void *tz) {
    init_hooks();
    int ret = real_gettimeofday(tv, tz);
    if (ret != 0) return ret;
    
    if (initialized) {
        struct timespec current_real;
        current_real.tv_sec = tv->tv_sec;
        current_real.tv_nsec = tv->tv_usec * 1000;
        
        struct timespec virtual_time;
        calculate_virtual_time(tb_realtime, current_real, &virtual_time);
        
        tv->tv_sec = virtual_time.tv_sec;
        tv->tv_usec = virtual_time.tv_nsec / 1000;
    }
    
    return ret;
}

extern "C" int usleep(useconds_t usec) {
    init_hooks();
    double current_factor = get_factor();
    if (current_factor <= 0.0) current_factor = 1.0; // Avoid division by zero
    return real_usleep((useconds_t)(usec / current_factor));
}

extern "C" unsigned int sleep(unsigned int seconds) {
    init_hooks();
    double current_factor = get_factor();
    if (current_factor <= 0.0) current_factor = 1.0;
    // sleep returns remaining time, but we can't easily scale that back perfectly if interrupted.
    // We'll just scale the input.
    return real_sleep((unsigned int)(seconds / current_factor));
}

extern "C" int nanosleep(const struct timespec *req, struct timespec *rem) {
    init_hooks();
    double current_factor = get_factor();
    if (current_factor <= 0.0) current_factor = 1.0;
    
    struct timespec scaled_req;
    double total_sec = req->tv_sec + req->tv_nsec / 1e9;
    double scaled_total_sec = total_sec / current_factor;
    
    scaled_req.tv_sec = (time_t)scaled_total_sec;
    scaled_req.tv_nsec = (long)((scaled_total_sec - scaled_req.tv_sec) * 1e9);
    
    return real_nanosleep(&scaled_req, rem);
}

// Exported function to change speed
SPEEDPATCH_API void ChangeSpeed(double factor_) {
    std::lock_guard<std::mutex> lock(time_mutex);
    // Force an update of the timebases before changing factor
    // We need current time for this.
    struct timespec mono, rt;
    if (real_clock_gettime) {
        real_clock_gettime(CLOCK_MONOTONIC, &mono);
        update_timebase(tb_monotonic, mono);
        
        real_clock_gettime(CLOCK_REALTIME, &rt);
        update_timebase(tb_realtime, rt);
    }
    
    // For Linux with shared memory, we don't strictly need this exported function to set the factor
    // if we are using shared memory. But if we want to support local setting:
    local_factor = factor_;
}
