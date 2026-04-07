#define _POSIX_C_SOURCE 199309L
#include "Signal.h"
#include "timer.h"
#include <memory.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h> 
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define ITERATIONS 101000000

bool isSilent = false;  

struct Data { 
    int first, second;
} data = {0};

struct Statistic {
    int down_down, down_up, up_down, up_up;
} statistic = {0};

void resetStatistics() {
    memset(&data, 0, sizeof(data));
    memset(&statistic, 0, sizeof(statistic));
}

void collectStatistics() {
    struct Data copy = data;
    if (copy.first && copy.second) statistic.up_up++;
    if (copy.first && !copy.second) statistic.up_down++;
    if (!copy.first && copy.second) statistic.down_up++;
    if (!copy.first && !copy.second) statistic.down_down++;
}

void printStatistics() {
    struct Statistic copy = statistic;
    printf(
        "PPID:%d PID:%5d DD:%4d DU:%4d UD:%4d UU:%4d\n",
        getppid(),
           getpid(),
           copy.down_down,
           copy.down_up,
           copy.up_down,
           copy.up_up
    );
}

void timerHandler() { collectStatistics(); }

void usr1Handler() { isSilent = true; }

void usr2Handler() { isSilent = false; }
int main() {
    Signal(SIGUSR1, usr1Handler);
    Signal(SIGUSR2, usr2Handler);
    timer_t timer = createTimer(timerHandler);
    if (timer == NULL) {
        fprintf(stderr, "createTimer() failed\n");
        return EXIT_FAILURE;
    }
    startTimer(timer, convertToMilliseconds(1));
    while (true) {
        resetStatistics();
        for (int i = 0; i < ITERATIONS; i++) {
            data.first = 0;
            data.second = 0;
            data.first = 1;
            data.second = 1;
        }
        if (!isSilent) {
            printStatistics();
            sleep(1);
        }
    }
    return EXIT_SUCCESS;
}
