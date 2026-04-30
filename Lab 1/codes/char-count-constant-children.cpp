#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>      // read, write, fork, pipe, lseek
#include <fcntl.h>       // open
#include <sys/stat.h>    // fstat
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>

#define P 3  // Number of child processes

int children_completed = 0; // Number of completedd children

// Signal handler for SIGINT
void sigint_handler(int signo) {
    int active_children = P - children_completed;
    printf("\nActive children = %d\n", active_children);
}

void explain_wait_status(pid_t pid, int status) {
    if (WIFEXITED(status))
        fprintf(stderr, "Child with PID = %ld terminated normally, exitstatus = %d\n", (long)pid, WEXITSTATUS(status));
    else if (WIFSIGNALED(status))
        fprintf(stderr, "Child with PID = %ld was terminated by a signal,signo = %d\n", (long)pid, WTERMSIG(status));
    else if (WIFSTOPPED(status))
        fprintf(stderr, "Child with PID = %ld has been stopped by a signal,signo = %d\n", (long)pid, WSTOPSIG(status));
    else {
        fprintf(stderr, "%s: Internal error: Unhandled case, PID = %ld,status = %d\n", __func__, (long)pid, status);
        exit(1);
    }
    fflush(stderr);
}

void child(const char *filename, off_t start, off_t len, char target, int pipe_fd) { //off_t is a 32-bit signed int that shows the file offset, measured in bytes from the beginning of a file
    int input_fd = open(filename, O_RDONLY);  // Open the file in read-only mode
        
    if (input_fd == -1) {
        perror("[Dispatcher] Error opening file");
        exit(EXIT_FAILURE);
    } 

    if (lseek(input_fd, start, SEEK_SET) == -1) { // Set the file pointer to the starting position for this child
        perror("lseek");
        exit(EXIT_FAILURE);
    }

    int count = 0;
    off_t bytes_read_total = 0;
    char buff[1024];
    ssize_t rcnt;

    while (bytes_read_total < len) {
        // Determine number of bytes to read (do not read past this segment)
        ssize_t to_read = sizeof(buff);
        if (to_read > len - bytes_read_total)
            to_read = len - bytes_read_total;

        rcnt = read(input_fd, buff, to_read);
        if (rcnt == 0) {  // End-of-file reached
            break;
        }
        if (rcnt == -1) {
            perror("read");
            exit(EXIT_FAILURE);
        }

        // Count occurrences of the target character in the buffer
        for (ssize_t i = 0; i < rcnt; i++) {
            if (buff[i] == target)
                count++;
        }
        bytes_read_total += rcnt;
        sleep(5);
    }

    // Write the counter to the parent through the pipe
    int idx = 0; // used to know how many bytes of count have been written to the pipe
    ssize_t wcnt; // the loop below is used so that we are certain we have written the correct amount of bytes of count(write() may not put the correct amount of bytes in one call)
    do {
        wcnt = write(pipe_fd, &count+idx, sizeof(count)-idx);
        if(wcnt < 0){
        /* error */
        perror("write");
        exit(EXIT_FAILURE);
        }
        idx += wcnt;
    } while (idx < sizeof(count));

    close(input_fd);
    close(pipe_fd); // close write end of pipe
    exit(EXIT_SUCCESS);
}



int main(int argc, char *argv[]){

    // Set up SIGINT handler
    struct sigaction sa;
    sigset_t sigset;
    sigemptyset(&sigset); // Initialize the signal set to be empty
    sa.sa_handler = sigint_handler;
    sa.sa_flags = SA_RESTART;
    sa.sa_mask = sigset;      //used for blocking all the signals that the mask contains 
    if (sigaction(SIGINT, &sa, NULL) == -1) {
        perror("sigaction");
        exit(EXIT_FAILURE);
    }

    // Open the file
    char target = argv[2][0];
    int input_fd = open(argv[1], O_RDONLY);
    if (input_fd == -1) {
        perror("open");
        exit(EXIT_FAILURE);
    }

    // Get file size
    struct stat st;
    if (fstat(input_fd, &st) == -1) {
        perror("fstat");
        exit(EXIT_FAILURE);
    }

    off_t file_size = st.st_size;

    // Calculate segment size for each child
    off_t seg_size = file_size / P;
    off_t remainder = file_size % P;

    // Create pipe to communicate
    int fd[2];
    if (pipe(fd) == -1) {
         perror("pipe");
         exit(EXIT_FAILURE);
    }

    pid_t pid;
    // for loop to create P children
    for (int i = 0; i < P; i++) {
        pid = fork();

        if (pid < 0) {
            perror("fork");
            exit(EXIT_FAILURE);
        }
        else if (pid == 0) {
            // Child process:  
            signal(SIGINT, SIG_IGN);
            // Close the read end of its pipe
          
            close(fd[0]);

            // Compute the starting offset and segment length for this child.
            off_t start = i * seg_size;
            off_t len = seg_size;
            if (i == P - 1)
                len += remainder;  // Last child gets leftover bytes

            child(argv[1], start, len, target, fd[1]); // child's fuction
        }
    }

    close(fd[1]); // close the write end of the parent

    int total = 0;
    int count;
    int status;

    for (int i = 0; i < P; i++) {
        // read the pipe
        if (read(fd[0], &count, sizeof(count)) < 0) {
                perror("read from pipe");
        }
        total += count;
        // Wait child process to finish
        pid = wait(&status);
        explain_wait_status(pid, status);
        children_completed++;  // Update counter of finished children
        sleep(5);
    }

    // printf("%d children worked\n", children_completed);
    printf("Total occurrences of character '%c': %d\n", target, total);
    close(fd[0]); // close the read end of the parent
    close(input_fd);
    return 0;
}                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            
