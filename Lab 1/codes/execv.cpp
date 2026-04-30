#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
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

void child(char *args[]) {
    if (execv(args[0], args) == -1) {
        perror("execv");
        exit(EXIT_FAILURE);
    }
}
void parent(){
        int status;
        pid_t p = wait(&status);
        explain_wait_status(p, status);
}

int main(int argc, char *argv[]) {
    pid_t p = fork();

    if (p < 0) {
        perror("fork");
        exit(EXIT_FAILURE);
    }
    else if (p == 0) {
        char *args[] = {"../LAB-EXER1/a1.1-C", argv[1], argv[2], argv[3], NULL};
        child(args);
    }
    else {
        parent();
    }

    return 0;
}
