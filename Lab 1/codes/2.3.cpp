#include <stdio.h>
#include <unistd.h>   // Για read, write, close
#include <fcntl.h>    // Για open
#include <stdlib.h>
#include <sys/wait.h>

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

void parent(){
        int status;
        pid_t p = wait(&status);
        explain_wait_status(p, status);
}

void child(int input_fd, char target_char){
        int count = 0;
        char buff[1024];
        ssize_t rcnt;

        while (1){
                rcnt = read(input_fd, buff, sizeof(buff) - 1);  // Read up to buffer size - 1

                if (rcnt == 0) { // End of file reached
                
                break;
                }
                if (rcnt == -1) {  // Read error
                        perror("read");
                        close(input_fd);
                        break;
                }

                // count occurrences of a character)
                for (ssize_t i = 0; i < rcnt; i++) {
                        if (buff[i] == target_char) {
                                count++;
                        }
                }
        }

        buff[rcnt] = '\0';  // null-terminator for safe strings operations
        printf("Characher '%c' appears %d times\n", target_char, count);  // print total appearances

}

int main(int argc, char *argv[]) {
        char target_char = argv[2][0];
        int input_fd = open(argv[1], O_RDONLY);  // Open file for reading

        // Open error 
        if (input_fd == -1) {
            perror("open");
            return 1;
        }

        pid_t p;

        p = fork();

        if(p<0) {
                perror("fork");
        }
        else if (p==0){
                child(input_fd, target_char);
                return 0;
        }
        else {
                parent();
                close(input_fd);        
        }
}

