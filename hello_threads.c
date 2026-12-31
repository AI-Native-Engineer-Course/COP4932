// counter.c -- a shared counter incremented by many threads
// Build: gcc -O2 -pthread counter.c -o counter
// Run:   ./counter <threads> <iterations> race|mutex|atomic
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// volatile only stops the compiler from merging the
// increments. It does NOT make ++ atomic!
volatile long counter = 0;
long iterations;

void *racy_worker(void *arg) {
    for (long i = 0; i < iterations; i++)
        counter++;          // really: load, add 1, store
    return NULL;
}

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void *mutex_worker(void *arg) {
    for (long i = 0; i < iterations; i++) {
        pthread_mutex_lock(&lock);
        counter++;      // one at a time
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

atomic_long acounter = 0;

void *atomic_worker(void *arg) {
    for (long i = 0; i < iterations; i++)
        // one indivisible hardware instruction:
        atomic_fetch_add(&acounter, 1);
    return NULL;
}

static double now(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

int main(int argc, char **argv) {
    int nthreads = argc > 1 ? atoi(argv[1]) : 4;
    iterations   = argc > 2 ? atol(argv[2]) : 1000000;
    const char *mode = argc > 3 ? argv[3] : "race";
    if (nthreads < 1 || nthreads > 64) { fprintf(stderr, "1..64 threads\n"); return 1; }

    void *(*fn)(void *) = racy_worker;
    if (strcmp(mode, "mutex") == 0)  fn = mutex_worker;
    if (strcmp(mode, "atomic") == 0) fn = atomic_worker;

    pthread_t tid[64];
    double t0 = now();
    for (int t = 0; t < nthreads; t++)
        pthread_create(&tid[t], NULL, fn, NULL);
    for (int t = 0; t < nthreads; t++)
        pthread_join(tid[t], NULL);
    double secs = now() - t0;

    long expected = nthreads * iterations;
    long got = (fn == atomic_worker) ? atomic_load(&acounter) : counter;
    printf("%-6s expected %ld, got %ld (lost %ld) in %.3f s\n",
           mode, expected, got, expected - got, secs);
    return 0;
}
