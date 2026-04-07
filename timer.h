#pragma once
#include <signal.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static timer_t createPeriodicTimer(void (*handler)(union sigval), union sigval val) {
    timer_t timerId = NULL;
    struct sigevent timerSignalEvent = {
        .sigev_notify = SIGEV_THREAD,
        .sigev_notify_function = handler,
        .sigev_value = val
    };
    timer_create(CLOCK_REALTIME, &timerSignalEvent, &timerId);
    return timerId;
}

static timer_t createTimer(void (*handler)()) {
    return createPeriodicTimer(
        (void (*)(union sigval))handler,
                               (union sigval){.sival_int = 0}
    );
}

static void startTimer(timer_t timerId, long long nanoseconds) {
    struct itimerspec timerSpec = {
        .it_value.tv_sec = nanoseconds / 1000000000,
        .it_value.tv_nsec = nanoseconds % 1000000000,
        .it_interval.tv_sec = nanoseconds / 1000000000,
        .it_interval.tv_nsec = nanoseconds % 1000000000
    };
    timer_settime(timerId, 0, &timerSpec, NULL);
}

static inline long long convertToNanoseconds(int nanoseconds) { return nanoseconds; }

static inline long long convertToMicroseconds(int microseconds) { return microseconds * 1000; }

static inline long long convertToMilliseconds(int milliseconds) { return milliseconds * 1000000; }

static inline long long convertToSeconds(int seconds) { return seconds * 1000000000; }

