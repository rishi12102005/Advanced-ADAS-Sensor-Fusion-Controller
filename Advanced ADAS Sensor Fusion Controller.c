/*
 * QNX Neutrino x86_64 - standalone POSIX C simulation
 * Problem Statement PS1: Advanced ADAS Sensor Fusion Controller
 *
 * Hardware inputs are simulated. This program does not access Raspberry Pi GPIO,
 * I2C, SPI, CAN, ADC, camera or medical/vehicle hardware.
 *
 * Build (QNX SDP terminal):
 *   qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -pthread "Advanced ADAS Sensor Fusion Controller.c" -o PS01
 *
 * Run:
 *   ./PS01 [duration_seconds]
 */
#define _QNX_SOURCE 1
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define SAMPLE_PERIOD_MS 200
#define DEFAULT_DURATION_SEC 15
#define HIGH_THRESHOLD 75.0
#define LOW_THRESHOLD 25.0

typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t changed;
    int running;
    unsigned long sequence;
    double value;
    int fault;
    int alarm;
    unsigned long samples;
    unsigned long alarms;
} shared_state_t;

static shared_state_t state = {
    PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER,
    1, 0UL, 0.0, 0, 0, 0UL, 0UL
};

static unsigned int rng_state = 0xa5100001U;

static unsigned int next_random(void)
{
    rng_state = rng_state * 1664525U + 1013904223U;
    return rng_state;
}

static double random_value(void)
{
    return (double)(next_random() % 10001U) / 100.0;
}

static void sleep_ms(long milliseconds)
{
    struct timespec req;
    req.tv_sec = milliseconds / 1000L;
    req.tv_nsec = (milliseconds % 1000L) * 1000000L;
    while (nanosleep(&req, &req) == -1 && errno == EINTR) {
        /* Resume interrupted sleep. */
    }
}

static void *acquisition_task(void *arg)
{
    (void)arg;
    while (1) {
        double sample = random_value();
        int injected_fault = ((next_random() % 37U) == 0U);

        pthread_mutex_lock(&state.lock);
        if (!state.running) {
            pthread_mutex_unlock(&state.lock);
            break;
        }
        state.sequence++;
        state.samples++;
        state.value = sample;
        state.fault = injected_fault;
        pthread_cond_signal(&state.changed);
        pthread_mutex_unlock(&state.lock);

        sleep_ms(SAMPLE_PERIOD_MS);
    }
    return NULL;
}

static void *supervisor_task(void *arg)
{
    (void)arg;
    unsigned long last_sequence = 0UL;

    for (;;) {
        double value;
        int fault;
        unsigned long sequence;

        pthread_mutex_lock(&state.lock);
        while (state.running && state.sequence == last_sequence) {
            pthread_cond_wait(&state.changed, &state.lock);
        }
        if (!state.running) {
            pthread_mutex_unlock(&state.lock);
            break;
        }
        value = state.value;
        fault = state.fault;
        sequence = state.sequence;
        last_sequence = sequence;
        pthread_mutex_unlock(&state.lock);

        /*
         * A detected fault or out-of-range value is treated as a high-priority
         * event. The exact threshold is a simulation parameter, not a clinical,
         * automotive or industrial safety limit.
         */
        int alarm = fault || value >= HIGH_THRESHOLD || value <= LOW_THRESHOLD;

        pthread_mutex_lock(&state.lock);
        if (alarm) {
            state.alarms++;
        }
        state.alarm = alarm;
        pthread_mutex_unlock(&state.lock);

        printf("[PS01] seq=%lu | fusion confidence=%6.2f | sensor_fault=%s | priority=%s\n",
               sequence, value, fault ? "YES" : "NO",
               alarm ? "HIGH" : "NORMAL");
        fflush(stdout);
    }
    return NULL;
}

static int parse_duration(int argc, char **argv)
{
    char *end = NULL;
    long value;

    if (argc < 2) {
        return DEFAULT_DURATION_SEC;
    }
    errno = 0;
    value = strtol(argv[1], &end, 10);
    if (errno != 0 || end == argv[1] || *end != '\0' || value < 1 || value > 3600) {
        fprintf(stderr, "Usage: %s [duration_seconds: 1..3600]\n", argv[0]);
        return -1;
    }
    return (int)value;
}

int main(int argc, char **argv)
{
    pthread_t acquisition_thread;
    pthread_t supervisor_thread;
    int duration = parse_duration(argc, argv);
    int rc;

    if (duration < 1) {
        return EXIT_FAILURE;
    }

    printf("\n============================================================\n");
    printf("QNX REAL-TIME SIMULATION - PS01\n");
    printf("Advanced ADAS Sensor Fusion Controller\n");
    printf("Objective: Fuse multiple sensor streams within deterministic deadlines to support collision-risk decisions.\n");
    printf("Simulated inputs: camera confidence, IMU acceleration, range\n");
    printf("Monitored parameter: fusion confidence; alarm bounds: <= %.1f or >= %.1f\n",
           LOW_THRESHOLD, HIGH_THRESHOLD);
    printf("Runtime: %d seconds | x86_64 | POSIX pthreads\n", duration);
    printf("============================================================\n\n");

    rc = pthread_create(&acquisition_thread, NULL, acquisition_task, NULL);
    if (rc != 0) {
        fprintf(stderr, "pthread_create(acquisition) failed: %s\n", strerror(rc));
        return EXIT_FAILURE;
    }

    rc = pthread_create(&supervisor_thread, NULL, supervisor_task, NULL);
    if (rc != 0) {
        pthread_mutex_lock(&state.lock);
        state.running = 0;
        pthread_cond_broadcast(&state.changed);
        pthread_mutex_unlock(&state.lock);
        pthread_join(acquisition_thread, NULL);
        fprintf(stderr, "pthread_create(supervisor) failed: %s\n", strerror(rc));
        return EXIT_FAILURE;
    }

    sleep_ms((long)duration * 1000L);

    pthread_mutex_lock(&state.lock);
    state.running = 0;
    pthread_cond_broadcast(&state.changed);
    pthread_mutex_unlock(&state.lock);

    rc = pthread_join(acquisition_thread, NULL);
    if (rc != 0) {
        fprintf(stderr, "pthread_join(acquisition) failed: %s\n", strerror(rc));
    }
    rc = pthread_join(supervisor_thread, NULL);
    if (rc != 0) {
        fprintf(stderr, "pthread_join(supervisor) failed: %s\n", strerror(rc));
    }

    pthread_mutex_lock(&state.lock);
    printf("\n-------------------- FINAL SUMMARY --------------------\n");
    printf("Problem statement : PS01 - Advanced ADAS Sensor Fusion Controller\n");
    printf("Samples processed : %lu\n", state.samples);
    printf("High-priority events: %lu\n", state.alarms);
    printf("Last monitored value: %.2f\n", state.value);
    printf("Final alarm state : %s\n", state.alarm ? "ACTIVE" : "NORMAL");
    printf("Execution status  : COMPLETED (software simulation)\n");
    pthread_mutex_unlock(&state.lock);

    return EXIT_SUCCESS;
}
