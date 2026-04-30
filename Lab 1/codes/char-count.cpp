#include <stdio.h>
#include <unistd.h>   // Για read, write, close
#include <fcntl.h>    // Για open

int main(int argc, char *argv[]) {

char target_char = argv[3][0];
char buff[1024];  // Buffer for reading data
ssize_t wcnt, rcnt; //signed interger used for counting bytes from [-1,SSIZE_MAX] where ssize_max is the max size of an array
int input_fd = open(argv[1], O_RDONLY);  // Open file for reading
int output_fd = open(argv[2], O_WRONLY | O_CREAT | O_TRUNC, S_IRUSR | S_IWUSR); // Open file for writing ||| 0_TRUNC erases the content of the already existing file
int count = 0;

// Error opening the input file
if (input_fd == -1) {
    perror("problem opening reading file\n");
    // perror("open");
    return 1;
}

// Error opening the output fiel
if (output_fd == -1) {
    perror("problem opening writing file\n");
    // perror("open");
    return 1;
}

// Reading the input file and count the occurrences of the character
while (1)  {
    rcnt = read(input_fd, buff, sizeof(buff) -1);  // Read up to buffer size - 1
    if (rcnt == 0) { // End of file reached
        close(input_fd);   // close input file
        break;
    }
    if (rcnt == -1) {  // Read error
        perror("read");
        return 1;
    }

    // count occurrences of the character
    for (ssize_t i = 0; i < rcnt; i++) {
        if (buff[i] == target_char) {
            count++;
        }
    }
}
buff[rcnt] = '\0';  // Null-terminate the buffer                                                                       

// Writing the result to output file
char result[50];
int len = snprintf(result, sizeof(result), "Character '%c' found %d times\n", target_char, count);
int idx = 0;
do {
    wcnt = write(output_fd, result + idx, len - idx);
    if (wcnt == -1){ // error 
          perror("write");
          return 1;
    }
    idx += wcnt;
  } 
while (idx < len);

// Close  output file
close(output_fd);
return(0);
}

