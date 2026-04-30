#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>   // Για read, write, close
#include <fcntl.h>    // Για open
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

void parent(pid_t childpid, int x){
        printf("my child's pid: %d\n", childpid);
        printf("my variable's value is %d\n", x);
}

void child(pid_t childpid, pid_t parentpid,int x){
        printf("hellow world,\nmy pid: %d\nmy parent's pid: %d\n", childpid, parentpid);
        printf("my variable's value is %d\n", x);
}

int main(int argc, char *argv[]) {

        pid_t p, childpid, parentpid;
        childpid = -1;
        parentpid = -1;
        int status;
        int x = 0;

        p = fork();

        if(p<0) {
                perror("fork");
        }
        else if (p==0){
                childpid = getpid(); // getpid() gets the pid of the called proccess 
                parentpid = getppid(); // getppid() gets the parent of the above
                x = 1;
                child(childpid, parentpid, x);
                return 0;
        }
        else {
                x = 2;
                parent(p, x);
        }

        p = wait(&status);
        explain_wait_status(p, status);
        return 0;
}

