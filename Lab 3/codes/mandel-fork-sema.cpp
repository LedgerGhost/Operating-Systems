/*
 * mandel.c
 *
 * A program to draw the Mandelbrot Set on a 256-color xterm.
 *
 */

#include <stdio.h>
#include <unistd.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <semaphore.h>
#include <sys/wait.h>

/*TODO header file for m(un)map*/

#include "mandel-lib.h"

#define MANDEL_MAX_ITERATION 100000

int N; // the number of processes we use to print the mandelbrot
sem_t *proc_sem;

/***************************
 * Compile-time parameters *
 ***************************/

/*
 * Output at the terminal is is x_chars wide by y_chars long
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

/*
 * This function computes a line of output
 * as an array of x_char color values.
 */
void compute_mandel_line(int line, int color_val[])
{
        /*
         * x and y traverse the complex plane.
         */
        double x, y;

        int n;
        int val;

        /* Find out the y value corresponding to this line */
        y = ymax - ystep * line;

        /* and iterate for all points on this line */
        for (x = xmin, n = 0; n < x_chars; x+= xstep, n++) {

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
void output_mandel_line(int fd, int color_val[])
{
        int i;

        char point ='@';
        char newline='\n';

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

void compute_and_output_mandel_line(int fd, int line)
{
         /*
         * A temporary array, used to hold color values for the line being drawn
         */
         int color_val[x_chars];
         int id = line; // the current process

         //  printf("process: %d\n", id);

         for (int L=line; L < y_chars; L += N) {

            compute_mandel_line(L, color_val);
            // wait on this process's semaphore
            if (sem_wait(&proc_sem[id]) == -1) {
                  perror("sem_wait");
                  _exit(1);
            }

            output_mandel_line(fd, color_val);

            // signal next process in ring
            if (sem_post(&proc_sem[(id + 1) % N]) == -1) {
                  perror("sem_post");
                  _exit(1);
            }
         }

}

/*
 * Create a shared memory area, usable by all descendants of the calling
 * process.
 */
void *create_shared_memory_area(unsigned int numbytes)
{
        int pages;
        void *addr;

        if (numbytes == 0) {
                fprintf(stderr, "%s: internal error: called for numbytes == 0\n", __func__);
                exit(1);
        }

        /*
         * Determine the number of pages needed, round up the requested number of
         * pages
         */
        pages = (numbytes - 1) / sysconf(_SC_PAGE_SIZE) + 1;

        /* Create a shared, anonymous mapping for this number of pages */
        /* TODO:  
                addr = mmap(...)
        */
         addr = mmap(NULL, pages * sysconf(_SC_PAGE_SIZE), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
         if (addr == MAP_FAILED) {
            perror("mmap");
            exit(1);
         }

        return addr;
}

void destroy_shared_memory_area(void *addr, unsigned int numbytes) {
        int pages;

        if (numbytes == 0) {
                fprintf(stderr, "%s: internal error: called for numbytes == 0\n", __func__);
                exit(1);
        }

        /*
         * Determine the number of pages needed, round up the requested number of
         * pages
         */
        pages = (numbytes - 1) / sysconf(_SC_PAGE_SIZE) + 1;

        if (munmap(addr, pages * sysconf(_SC_PAGE_SIZE)) == -1) {
                perror("destroy_shared_memory_area: munmap failed");
                exit(1);
        }
}

int main(int argc, char *argv[]) {

         N= atoi(argv[1]);

         xstep = (xmax - xmin) / x_chars;
         ystep = (ymax - ymin) / y_chars;

         // allocate semaphores for N processes
         proc_sem = create_shared_memory_area(sizeof(sem_t) * N);

         // init: sem[0]=1 to start process 0, others=0
         for (int i = 0; i < N; ++i) {
            if (sem_init(&proc_sem[i], 1, (i == 0) ? 1 : 0) == -1) {
               perror("sem_init"); exit(1);
               }
         }

        /*
         * draw the Mandelbrot Set, one line at a time.
         * Output is sent to file descriptor '1', i.e., standard output.
         */
         for (int i = 0; i < N; ++i) {
            if (fork() == 0) {
               compute_and_output_mandel_line(1, i);
               return 0;
            }
         }

         for (int i = 0; i < N; ++i) wait(NULL);

         // cleanup semaphores
         for (int i = 0; i < N; ++i) sem_destroy(&proc_sem[i]);
         destroy_shared_memory_area(proc_sem, sizeof(sem_t) * N);

         reset_xterm_color(1);
         return 0;
}
