#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include <string.h>
#include <signal.h>
#include <sys/stat.h>
#include <fcntl.h>

#define SEGMENT_SIZE 100
#define MAX_WORKERS 10000
#define MAX_SEGMENTS 10000

int worker_flag = 1;                   // worker's flag to terminate its process
int fd;                                // file descriptor
int currently_available_workers = 0;   // active workers
int wanted_available_workers = 0;      // how many workers the user wants at that moment
char character_to_search;              // target character to search (argv[2][0])
int counter = 0;                       // current occurrences of target character  
int segments_completed = 0;            // completed segments
off_t total_segments = 0;              // total segments of the file 
pid_t pid;                             // stores dipatcher's pid, see below (main)
int fdfd[2];                           // F => D pipe
int dffd[2];                           // D => F pipe

// Current_Status structure: stores the percentage of the searched file and the occurrences of the target character so far
typedef struct{
   float percentage;
   int occurrences;
} Current_Status;

// Workers structure: stores the worker's PID and its communication fds.
typedef struct {
   pid_t pid;          // PID of the worker
   int work_pipe_fd;   // Write end for sending work to the worker
   int result_pipe_fd; // Read end for receiving result from the worker
   int active_segment; // active received work
} Workers;

// Work structure: defines a file segment.
typedef struct {
    off_t start;   // Starting byte offset for this work segment
    off_t length;  // Number of bytes to process
} Work;

Workers worker_list[MAX_WORKERS];
Work work_pool[MAX_SEGMENTS]; 
Work reassign_work_pool[MAX_SEGMENTS];

//////////////////////////////////////////         WORKER        //////////////////////////////////////////

// function to handle SIGTERM for worker
void handle_term(int sig){
   worker_flag = 0;
}

// worker's fuction
void worker(int job_pipe_fd, int fd, char target_char, int result_fd, const char *filename) {

   fd = open(filename, O_RDONLY);  // Open the file in read-only mode
   
   if (fd == -1) {
      perror("[Dispatcher] Error opening file");
      exit(EXIT_FAILURE);
   }
   
   // Set up the signal handler for SIGTERM (termination of workers)
   struct sigaction sa1;
   sa1.sa_handler = handle_term;
   sigemptyset(&sa1.sa_mask);
   sa1.sa_flags = SA_RESTART;

   // Register the signal handler
   if (sigaction(SIGTERM, &sa1, NULL) == -1) {
      perror("dispatcher: sigaction");
      exit(EXIT_FAILURE);
   }
   
   Work job;
   ssize_t bytes;
   while (worker_flag){
      // Read a job request from the dispatcher
      // handle interrupted system call 
      while(((bytes = read(job_pipe_fd, &job, sizeof(job))) < 0) && errno == EINTR){
         continue;
      }
      if(bytes != sizeof(job)){
         // perror("Worker: Failed to receive job request");
         exit(EXIT_FAILURE);
      } 

      // Read the requested part of the file and count occurrences of the character
      int count = 0;
      char buffer[job.length];
      ssize_t read_bytes;
      ssize_t processed = 0; 
      while (processed < job.length) {

         // read_bytes = pread(fd, buffer, job.length, job.start);
         lseek(fd, job.start, SEEK_SET);
         read_bytes = read(fd, buffer, job.length);

          if (read_bytes < 0){
              perror("read_bytes");
              exit(EXIT_FAILURE);
          }
      
          if (read_bytes == 0)
              break;

          for (ssize_t i = 0; i < read_bytes; i++) {
              if (buffer[i] == target_char)
              count++;
          }

          processed += read_bytes;
      }
      buffer[read_bytes] = '\0';
      sleep(1);

      // Return the occurrences ensuring the full result is written using a do-while loop
      ssize_t written = 0;
      ssize_t total_bytes = sizeof(count);
      do {
          ssize_t w = write(result_fd, ((char *)&count) + written, total_bytes - written);
          if (w > 0) {
              written += w;
          } 
          else if (w == -1) {
              perror("Worker: Failed to send result");
              exit(EXIT_FAILURE);
          }
      } while (written < total_bytes);

  }

    // Close file descriptors and terminate
    close(job_pipe_fd);
    close(result_fd);
    exit(EXIT_SUCCESS);
}

//////////////////////////////////////////       DISPATCHER      //////////////////////////////////////////

// function to add workers
void add(int number, const char *filename){
    // Fork the specified number of child processes
    for (int i = 0; i < number; i++) {
        int dwfd[2], wdfd[2];
        pipe(dwfd);
        pipe(wdfd);
        pid_t worker_pid = fork();

        if (worker_pid == -1) {
            perror("Fork failed");
            exit(EXIT_FAILURE);
        } 
        else if (worker_pid == 0) {
            close(dwfd[1]); // close write end  D => W
            close(wdfd[0]); // close read end   W => D
            // Child performs worker's process
            worker(dwfd[0], fd, character_to_search, wdfd[1], filename);
        } 
        else {
            close(dwfd[0]); // close read end  D => W
            close(wdfd[1]); // close write end W => D
            worker_list[currently_available_workers].pid = worker_pid;
            worker_list[currently_available_workers].work_pipe_fd = dwfd[1];
            worker_list[currently_available_workers].active_segment = -1;
            worker_list[currently_available_workers++].result_pipe_fd = wdfd[0];
        }
    }
}

// function to remove workers
void rmv(int number){
   for(int i=0; i<number; i++){
      if(currently_available_workers > 0){
         kill(worker_list[currently_available_workers-1].pid, SIGTERM); // Stop
         close(worker_list[currently_available_workers-1].work_pipe_fd);    // close write end D => W
         close(worker_list[currently_available_workers-1].result_pipe_fd);  // close read end  W => D      
         currently_available_workers--;
      }
   }
}

// Signal handler for SIGUSR1 (add/remove commands) for dispatcher
void handle_usr1(int sig) {
    int number = 0;
    // Get number from frontend
    if (read(fdfd[0], &number, sizeof(number)) < 0) {
        perror("[Dispatcher] Error reading add/remove number from pipe");
        exit(EXIT_FAILURE);
    }
    // add if number is positive
    if (number < 0) {
      printf("[Dispatcher] remove command received for %d workers\n", -number);
      if(-number <= currently_available_workers) wanted_available_workers = wanted_available_workers + number;
      else wanted_available_workers = 0;    } 
    // remove if number is negative
    else if (number > 0) {
      printf("[Dispatcher] Received command to create %d workers\n", number);
      wanted_available_workers = wanted_available_workers + number;
    }
}

// Signal handler for SIGUSR2 (show progress/show process info commands) for depatcher
void handle_usr2(int sig){
   int command_id = -1; // zero for show progress, 1 for show process info 
   // Get number from frontend
   if (read(fdfd[0], &command_id, sizeof(command_id)) == -1) {
      perror("[Dispatcher] Error receiving (show progress)/(show process info) command_id from frontend via piping");
      exit(EXIT_FAILURE);
   }
   if(command_id == 0){
      Current_Status progress;
      progress.percentage = (double)segments_completed/total_segments * 100;
      progress.occurrences = counter;
      if(write(dffd[1], &progress, sizeof(progress)) != sizeof(progress)){  
         perror("[Dispatcher] Error sending progress data to frontend via piping");
         exit(EXIT_FAILURE);
      } 
   }
   else if(command_id == 1){
      for (int i = 0; i < currently_available_workers; i++) 
         if(write(dffd[1], &worker_list[i].pid, sizeof(worker_list[i].pid)) == -1){
            perror("[Dipatcher] Error sending process info data to frontend via piping");
         }
      pid_t end_of_worker_list = -2;
      if(write(dffd[1], &end_of_worker_list, sizeof(end_of_worker_list)) == -1){
         perror("[Dipatcher] Error sending process info data to frontend via piping");
      }
   }
}

// fuction that splits the file  into segments of SEGMENT_SIZE bytes for dispatcher
void file_segmentation(int fd) {
   struct stat st;
   if (fstat(fd, &st) == -1) {
       perror("[Dispatcher] Error getting file information");
       close(fd);
       exit(EXIT_FAILURE);
   }
   off_t file_size = st.st_size;
   total_segments = (file_size) / SEGMENT_SIZE;
   int remainder = (file_size) % SEGMENT_SIZE;
   for (int i = 0; i < total_segments; i++) {
       work_pool[i].start = i * SEGMENT_SIZE;
       work_pool[i].length = SEGMENT_SIZE;
   }
   // in case of a positive remainder: add one more segment with the length of the remainder
   if(remainder>0) {
      work_pool[total_segments].start = total_segments*SEGMENT_SIZE; 
      work_pool[total_segments++].length = remainder;
   }
}

// dispatcher's fuction
void dispatcher(int fd, const char *filename){
   close(fdfd[1]);  // close the write end of F => D pipe
   close(dffd[0]);  // close the read end of  D => F pipe

   // Set up the signal handler for SIGUSR1 (add command)
   struct sigaction sa1;
   sa1.sa_handler = handle_usr1;
   sigemptyset(&sa1.sa_mask);
   sa1.sa_flags = SA_RESTART;

   // Register the signal handler
   if (sigaction(SIGUSR1, &sa1, NULL) == -1) {
      perror("dispatcher: sigaction");
      exit(EXIT_FAILURE);
   }


   // Set up the signal handler for SIGUSR2 (remove command)
   struct sigaction sa2;
   sa2.sa_handler = handle_usr2;
   sigemptyset(&sa2.sa_mask);
   sa2.sa_flags = SA_RESTART;

   // Register the signal handler
   if (sigaction(SIGUSR2, &sa2, NULL) == -1) {
      perror("dispatcher: sigaction");
      exit(EXIT_FAILURE);
   }

   // Set up the signal handler for SIGPIPE (remove command)
   struct sigaction sa;
   sa.sa_handler = SIG_IGN;  // Ignore the signal
   sigemptyset(&sa.sa_mask);
   sa.sa_flags = 0;

   // Register the signal handler
   if (sigaction(SIGPIPE, &sa, NULL) == -1) {
       perror("sigaction");
   }

   // split the file into segments
   file_segmentation(fd);
   // start the assignment-search process
   int current_segment = 0;            // indicates the segment waiting to be assigned
   int total_reassign_segments = 0;   // current segments the reassign work pool contains
   int result;                         // stores the result of a single segmeny
   int diff;                           // difference between the currently workers and the amount of workers you want
   int status;                         // for waitpid
   pid_t kpid;                         // stores the return pid of waitpid fuction
   ssize_t wcnt, rcnt;
   pause();                            // wait till the first command from the user

   while(segments_completed < total_segments){
      
      diff = wanted_available_workers - currently_available_workers;
      // add workers
      if(diff > 0) add(diff, filename);
      // remove workers
      if(diff < 0) rmv(-diff);

      // assign a segment to each currently availble worker 
      if(current_segment < total_segments){
         for(int i = 0; ((i < currently_available_workers) && (current_segment < total_segments)); i++){
            // handle interrupted system call
            while( ((wcnt = write(worker_list[i].work_pipe_fd, &work_pool[current_segment], sizeof(Work))) < 0) && errno == EINTR){
               continue;
            }
            if (wcnt != sizeof(Work)) {
               perror("[Dispatcher] Error sending work to worker");  
            }
            worker_list[i].active_segment = current_segment++;
            sleep(1); 
         }
      }
      sleep(1);
      // take the assignment results
      for(int i = 0; i < currently_available_workers; i++){
         if(segments_completed == total_segments) break;
         if(worker_list[i].active_segment == -1) continue;
         // handle interrupted system call 
         while(((rcnt = read(worker_list[i].result_pipe_fd, &result, sizeof(result))) < 0) && errno == EINTR){
            continue;
         }
         if (rcnt != sizeof(result)) {
            reassign_work_pool[total_reassign_segments++] = work_pool[worker_list[i].active_segment]; 
         }
         else {
            counter += result;
            segments_completed++;
         }
         worker_list[i].active_segment = -1;

         sleep(1);
      }
      // Check if any worker has been terminated externally
      while ((kpid = waitpid(-1, &status, WNOHANG)) > 0) {
         for (int i=currently_available_workers-1; i >= 0; i--){
            if(worker_list[i].pid == kpid) {
               close(worker_list[i].work_pipe_fd);     // close write end D => W
               close(worker_list[i].result_pipe_fd);   // close read end  W => D
               worker_list[i] = worker_list[currently_available_workers-1];
               currently_available_workers--;
               wanted_available_workers--;
            }
         }
      }

      // Check if there is any reassignment of segment 
      while(total_reassign_segments > 0 && currently_available_workers > 0){
         for(int i = 0; i < currently_available_workers; i++){
            if (write(worker_list[i].work_pipe_fd, &reassign_work_pool[total_reassign_segments-1], sizeof(Work)) != sizeof(Work)) {
               perror("[Dispatcher] Error sending work to worker");  
            }
            if(read(worker_list[i].result_pipe_fd, &result, sizeof(result)) != sizeof(result)){
               perror("[Dispatcher] read from pipe"); 
            }
            else{
               counter += result;
               total_reassign_segments--; 
               segments_completed++;
               break;
            } 
         }
      sleep(1);
      }
      sleep(1);
   }

   printf("\nTotal occurrences = %d\n", counter);

   // signal the front end that the character search ends successfully
   kill(getppid(), SIGUSR2);

   // Check if any worker has been terminated externally
   while ((kpid = waitpid(-1, &status, WNOHANG)) > 0) {
      for (int i=currently_available_workers-1; i >= 0; i--){
         if(worker_list[i].pid == kpid) {
            close(worker_list[i].work_pipe_fd);     // close write end D => W
            close(worker_list[i].result_pipe_fd);   // close read end  W => D
            worker_list[i] = worker_list[currently_available_workers-1];
            currently_available_workers--;
         }
      }
   }
   // close any open pipe with the workers
   for(int i = 0; i < currently_available_workers; i++){
      kill(worker_list[i].pid, SIGTERM);
      close(worker_list[i].work_pipe_fd);     // close write end D => W
      close(worker_list[i].result_pipe_fd);   // close read end  W => D
   }

   // close open pipes with frontend
   close(fdfd[0]); // close the read end of  F => D pipe
   close(dffd[1]); // close the write end of D => F pipe

   exit(EXIT_SUCCESS);
}

//////////////////////////////////////////        FRONTEND        //////////////////////////////////////////

// Signal handler for SIGUSR2 (character search ends successfuly) for frontend
void frontend_handle_usr2(int sig){
    printf("[Frotend]: Application finished successfully\nDisconnection\n");
    int status;
    wait(&status);
    close(fdfd[1]); // close the write end of F => D pipe
    close(dffd[0]); // close the read  end of D => F pipe
    exit(EXIT_SUCCESS);
}

// frontend's function
void frontend() {
    close(fdfd[0]); // close the read end of  F => D pipe
    close(dffd[1]); // close the write end of D => F pipe
    
    // Set up the signal handler for SIGUSR2 (end of programm, disconnect)
    struct sigaction sa2;
    sa2.sa_handler = frontend_handle_usr2;
    sigemptyset(&sa2.sa_mask);
    sa2.sa_flags = SA_RESTART;

    // Register the signal handler
    if (sigaction(SIGUSR2, &sa2, NULL) == -1) {
        perror("dispatcher: sigaction");
        exit(EXIT_FAILURE);
    }

    char command[100]; // Buffer to hold the user's command
    ssize_t bytes_read;
    // Helping variables for scanning the user's command
    int num;
    char extra[50];

    while (1) {
        printf("[Frontend] Enter command (add/remove _ workers) or (show progress) or (show process info):\n[User] ");
        // Make sure the message is printed immediately
        fflush(stdout);  

        // Read the input from the user 
        bytes_read = read(STDIN_FILENO, command, sizeof(command) - 1);

        if (bytes_read < 0) {
            perror("Error reading input");
            exit(EXIT_FAILURE);
        }

        // Null-terminate the string after reading
        command[bytes_read] = '\0';


        // Check if the (add) command has the right form "add %d workers" 
        if (sscanf(command, "add %d %49s", &num, extra) == 2 && strcmp(extra, "workers") == 0) {
            if(num <= 0){
                printf("[Frontend] Please enter a positive integer\n");
                continue;
            }
            // Send the number to the dispatcher through the pipe
            if(write(fdfd[1], &num, sizeof(num)) < 0 ){
                perror("[FRONTEND]: error sending add command to dispatcher");
                exit(EXIT_FAILURE);
            }
            kill(pid, SIGUSR1);  // Signal the dispatcher
        }
        // Check if the (remove) command has the right form "remove %d workers"
        else if (sscanf(command, "remove %d %49s", &num, extra) == 2 && strcmp(extra, "workers") == 0) {
            if(num <= 0){
                printf("[Frontend] Please enter a positive integer\n");
                continue;
            }
            // Send the number to the dispatcher through the pipe
            num = -num;
            if(write(fdfd[1], &num, sizeof(num)) < 0 ){
                perror("[FRONTEND]: error sending remove command to dispatcher");
                exit(EXIT_FAILURE);
            } 
            kill(pid, SIGUSR1);  // Signal the dispatcher
        }
        // Check if the (show progress) command has the right form "show progress"
        else if (strncmp(command, "show progress\n", 14) == 0) {
            Current_Status progress;
            int command_id= 0; // 0 symbolizes the (show progress) command for the dipatcher
            write(fdfd[1], &command_id, sizeof(int)); 
            kill(pid, SIGUSR2);  // Signal the dispatcher
            if(read(dffd[0], &progress, sizeof(progress)) != sizeof(progress)){  
                perror("[Frontend] Error receiving progress data via piping");
                exit(EXIT_FAILURE);
            } 
            printf("%.2f work done, characters found so far = %d\n", progress.percentage, progress.occurrences);      
        }
        else if (strncmp(command, "show process info\n", 18) == 0) {
            int command_id = 1; // 1 symbolizes the (show process info) command for the dipatcher
            write(fdfd[1], &command_id, sizeof(int));             
            kill(pid, SIGUSR2);  // Signal the dispatcher
            printf("dispatcher, pid = %d\n", pid);
            pid_t worker_pid;
            while(read(dffd[0], &worker_pid, sizeof(pid_t)) == sizeof(pid_t)){
               if(worker_pid == -2) break;
               printf("worker, pid = %d\n", worker_pid);
            }
        }
        // In case a command is not valid
        else {
            printf("[Frontend] Unknown command\n");
        }
        usleep(50);
    }
}

//////////////////////////////////////////          MAIN          ////////////////////////////////////////// 

int main(int argc, char *argv[]) {
   fd = open(argv[1], O_RDONLY);  // Open the file in read-only mode
   
   if (fd == -1) {
      perror("[Dispatcher] Error opening file");
      exit(EXIT_FAILURE);
   }

   pipe(fdfd);  // pipe F => D
   pipe(dffd); // pipe D => F

   character_to_search = argv[2][0];
   pid = fork();  // Create a child process

   if (pid < 0) {
      perror("Fork failed");
      exit(EXIT_FAILURE);
   }

   if (pid == 0) {
      // Child process will run the dispatcher
      dispatcher(fd, argv[1]);
   } else {
      // Parent process will run the frontend
      frontend();
   }

   return 0;
}

