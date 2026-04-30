#include <stdio.h>
#include <unistd.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include "mandel-lib.h"

#define MANDEL_MAX_ITERATION 100000

/***************************
 * Compile-time parameters *
 ***************************/

/*
 * Output at the terminal is x_chars wide by y_chars long
 */
int y_chars = 50;
int x_chars = 90;

/*
 * The part of the complex plane to be drawn:
 * upper left corner is (xmin, ymax), lower right corner is (xmax, ymin)
 */
double xmin = -1.8, xmax = 1.0;
double ymin = -1.0, ymax = 1.0;

/*
 * Every character in the final output is
 * xstep x ystep units wide on the complex plane.
 */
double xstep;
double ystep;

/* Global variables for thread synchronization */
int NTHREADS;
sem_t *semaphores; // Array of semaphores for line synchronization

/* Signal handler for Ctrl-C */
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

/*
 * This function computes a line of output
 * as an array of x_char color values.
 */
void compute_mandel_line(int line, int color_val[]) {
    /* x and y traverse the complex plane */
    double x, y;
    int n;
    int val;

    /* Find out the y value corresponding to this line */
    y = ymax - ystep * line;

    /* and iterate for all points on this line */
    for (x = xmin, n = 0; n < x_chars; x += xstep, n++) {
        /* Compute the point's color value */
        val = mandel_iterations_at_point(x, y, MANDEL_MAX_ITERATION);
        if (val > 255)
            val = 255;

        /* And store it in the color_val[] array */
        val = xterm_color(val);
        color_val[n] = val;
    }
}

/*
 * This function outputs an array of x_char color values
 * to a 256-color xterm.
 */
void output_mandel_line(int fd, int color_val[]) {
    int i;
    char point = '@';
    char newline = '\n';

    for (i = 0; i < x_chars; i++) {
        /* Set the current color, then output the point */
        set_xterm_color(fd, color_val[i]);
        if (write(fd, &point, 1) != 1) {
            perror("compute_and_output_mandel_line: write point");
            exit(1);
        }
    }

    /* Now that the line is done, output a newline character */
    if (write(fd, &newline, 1) != 1) {
        perror("compute_and_output_mandel_line: write newline");
        exit(1);
    }
}

// Thread function to compute and output lines 
void *thread_function(void *arg) {
    int thread_id = *(int *)arg;
    int color_val[x_chars];

    // Process lines in stride pattern: i, i+NTHREADS, i+2*NTHREADS, ... 
    for (int line = thread_id; line < y_chars; line += NTHREADS) {

        compute_mandel_line(line, color_val);

        // wait w the semaphore to print
        if (sem_wait(&semaphores[thread_id]) < 0) {
            perror("Error in sem_wait");
            exit(1);
        }

        // Output the line 
        output_mandel_line(1, color_val);

        // Signal the next thread 
        if (sem_post(&semaphores[(thread_id + 1) % NTHREADS]) < 0) {
            perror("Error in sem_post");
            exit(1);
        }
    }

    free(arg);
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc != 2)
        usage(argv[0]);

    //number of threads as arg
    NTHREADS = atoi(argv[1]);
    if (NTHREADS <= 0) {
        fprintf(stderr, "Error: Number of threads must be positive\n");
        exit(1);
    }

    //step sizes
    xstep = (xmax - xmin) / x_chars;
    ystep = (ymax - ymin) / y_chars;

    // Set up signal handler for Ctrl+C
    if (signal(SIGINT, sigint_handler) == SIG_ERR) {
        perror("signal");
        exit(1);
    }

    // Initialize semaphores for synchronization 
    semaphores = (sem_t *)malloc(NTHREADS * sizeof(sem_t));
    if (!semaphores) {
        perror("Failed to allocate memory for semaphores");
        exit(1);
    }

    // Initialize semaphores, at the start only 1 
    if (sem_init(&semaphores[0], 0, 1) < 0) {
        perror("Error initializing first semaphore");
        exit(1);
    }

    for (int i = 1; i < NTHREADS; i++) {
        if (sem_init(&semaphores[i], 0, 0) < 0) {
            perror("Error initializing semaphores");
            exit(1);
        }
    }

    // Create the threads 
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

    // Wait for all threads to be done
    for (int i = 0; i < NTHREADS; i++) {
        if (pthread_join(threads[i], NULL) != 0) {
            perror("Failed to join thread");
            exit(1);
        }
    }

    // Clean up semaphores
    for (int i = 0; i < NTHREADS; i++) {
        if (sem_destroy(&semaphores[i]) < 0) {
            perror("Failed to destroy semaphore");
            exit(1);
        }
    }

    free(semaphores);
    reset_xterm_color(1);
    return 0;
}

