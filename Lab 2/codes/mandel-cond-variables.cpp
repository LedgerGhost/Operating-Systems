#include <stdio.h>
#include <unistd.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <pthread.h>
#include <signal.h>
#include "mandel-lib.h"

#define MANDEL_MAX_ITERATION 100000

int y_chars = 50;
int x_chars = 90;

double xmin = -1.8, xmax = 1.0;
double ymin = -1.0, ymax = 1.0;

double xstep;
double ystep;

/* Global thread synchronization variables */
int NTHREADS;
pthread_cond_t *conds;
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
int current_line_owner = 0;

/* Signal handler for graceful termination */
void sigint_handler(int signum) {
    reset_xterm_color(1);
    exit(1);
}

void usage(char *argv0) {
    fprintf(stderr, "Usage: %s thread_count\n\n"
            "    thread_count: The number of threads to create.\n",
            argv0);
    exit(1);
}

void compute_mandel_line(int line, int color_val[]) {
    double x, y;
    int n, val;
    y = ymax - ystep * line;

    for (x = xmin, n = 0; n < x_chars; x += xstep, n++) {
        val = mandel_iterations_at_point(x, y, MANDEL_MAX_ITERATION);
        if (val > 255)
            val = 255;
        val = xterm_color(val);
        color_val[n] = val;
    }
}

void output_mandel_line(int fd, int color_val[]) {
    int i;
    char point = '@';
    char newline = '\n';

    for (i = 0; i < x_chars; i++) {
        set_xterm_color(fd, color_val[i]);
        if (write(fd, &point, 1) != 1) {
            perror("output_mandel_line: write point");
            exit(1);
        }
    }

    if (write(fd, &newline, 1) != 1) {
        perror("output_mandel_line: write newline");
        exit(1);
    }
}

void *thread_function(void *arg) {
    int thread_id = *(int *)arg;
    int color_val[x_chars];

    for (int line = thread_id; line < y_chars; line += NTHREADS) {
        compute_mandel_line(line, color_val);

        pthread_mutex_lock(&mutex);
        while (current_line_owner != thread_id) {
            pthread_cond_wait(&conds[thread_id], &mutex);
        }

        output_mandel_line(1, color_val);

        current_line_owner = (thread_id + 1) % NTHREADS;
        pthread_cond_signal(&conds[current_line_owner]);

        pthread_mutex_unlock(&mutex);
    }

    free(arg);
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc != 2)
        usage(argv[0]);

    NTHREADS = atoi(argv[1]);
    if (NTHREADS <= 0) {
        fprintf(stderr, "Error: Number of threads must be positive\n");
        exit(1);
    }

    xstep = (xmax - xmin) / x_chars;
    ystep = (ymax - ymin) / y_chars;

    if (signal(SIGINT, sigint_handler) == SIG_ERR) {
        perror("signal");
        exit(1);
    }

    conds = malloc(NTHREADS * sizeof(pthread_cond_t));
    if (!conds) {
        perror("Failed to allocate memory for condition variables");
        exit(1);
    }

    for (int i = 0; i < NTHREADS; i++) {
        if (pthread_cond_init(&conds[i], NULL) != 0) {
            perror("Error initializing condition variable");
            exit(1);
        }
    }

    pthread_t threads[NTHREADS];
    for (int i = 0; i < NTHREADS; i++) {
        int *thread_id = malloc(sizeof(int));
        if (!thread_id) {
            perror("Failed to allocate memory for thread ID");
            exit(1);
        }
        *thread_id = i;
        if (pthread_create(&threads[i], NULL, thread_function, thread_id) != 0) {
            perror("Failed to create thread");
            exit(1);
        }
    }

    for (int i = 0; i < NTHREADS; i++) {
        if (pthread_join(threads[i], NULL) != 0) {
            perror("Failed to join thread");
            exit(1);
        }
    }

    for (int i = 0; i < NTHREADS; i++) {
        pthread_cond_destroy(&conds[i]);
    }
    free(conds);
    pthread_mutex_destroy(&mutex);

    reset_xterm_color(1);
    return 0;
}



