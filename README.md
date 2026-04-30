# Operating Systems Labs

This repository contains coursework material for the Operating Systems laboratory, focused on Linux system programming, process management, inter-process communication, thread synchronization, virtual memory, and shared memory.

The uploaded material is organized by lab. Each lab folder contains the submitted report PDF and the C/C++ source files selected for upload.

## Repository Structure

```text
Lab 1/
  OS01_rep.pdf
  codes/
    char-count.cpp
    helloworld-diffx-process.cpp
    2.3.cpp
    execv.cpp
    char-count-constant-children.cpp
    char-count-app.cpp

Lab 2/
  OS02_rep.pdf
  codes/
    simplesyncextented.cpp
    mandel-sema.cpp
    mandel-cond-variables.cpp

Lab 3/
  OS03_rep.pdf
  codes/
    mandel-fork-sema.cpp
    mandel-fork-nosema.cpp
```

## Lab 1 - System Calls, Processes, and IPC

Lab 1 introduces basic Linux system programming through file handling, process creation, and inter-process communication.

The first part replaces standard C file I/O with direct system calls. The character-counting program opens an input file with `open`, reads it with `read`, counts occurrences of a target character, and writes the result to an output file with `write`. The implementation also handles file creation/truncation and checks for common system call errors.

The second part studies process creation with `fork`. The exercises demonstrate parent/child PID handling, `wait`, independent address spaces after `fork`, and copy-on-write behavior. One program lets the child search for a character using a file descriptor inherited from the parent, while another uses `execv` to replace the child process image with a separate executable.

The third part uses multiple child processes to count characters in parallel. The input file is split into segments, each child scans one segment, and results are returned to the parent through pipes. A `SIGINT` handler prevents immediate termination on `Ctrl-C` and reports how many children are still active.

The final part designs a larger parallel character-counting application with three roles:

- Front-end: reads user commands and communicates with the dispatcher.
- Dispatcher: manages workers, assigns file chunks, gathers partial results, and tracks progress.
- Workers: receive chunks through pipes, scan them, and return counts.

Supported user actions include adding/removing workers, showing progress, and listing worker information. The design uses pipes and user-defined signals for coordination, with notes about possible improvements such as non-blocking reads and dynamic data structures.

## Lab 2 - Thread Synchronization

Lab 2 focuses on synchronization in POSIX thread programs.

The first exercise starts from a simple program with two threads that update the same shared integer: one repeatedly increments it and the other repeatedly decrements it. Without synchronization, the final value is inconsistent because both threads access the shared variable concurrently. The submitted solution provides two synchronization variants:

- Atomic operations using GCC built-ins such as `__sync_fetch_and_add` and `__sync_fetch_and_sub`.
- POSIX mutexes using `pthread_mutex_lock` and `pthread_mutex_unlock`.

The report compares the unsynchronized, atomic, and mutex versions. The unsynchronized program is fastest but incorrect. The atomic version is faster than the mutex version for this small critical section because it avoids the heavier mutex overhead and possible blocking/context switching.

The second exercise parallelizes Mandelbrot set rendering with POSIX threads. The image is divided by output rows: thread `i` computes rows `i`, `i + NTHREADS`, `i + 2 * NTHREADS`, and so on. Two synchronization strategies are implemented:

- `mandel-sema.cpp`: uses one POSIX semaphore per thread to preserve output order.
- `mandel-cond-variables.cpp`: uses one condition variable per thread plus a mutex to control which thread may print next.

The report notes that the critical section is limited to output, while row computation is done outside the lock. This allows real parallel speedup. It also discusses resetting terminal colors on `Ctrl-C` with a signal handler.

## Lab 3 - Virtual Memory and Shared Memory

Lab 3 studies virtual memory mechanisms and process-based parallelism.

The first part of the lab uses `mmap` to inspect and manipulate process memory. The exercise covers:

- Printing the virtual memory map of a process.
- Allocating a private anonymous mapping.
- Finding the physical address behind a virtual address.
- Observing that a physical page may not be allocated until the memory is written.
- Mapping a file into memory.
- Creating a shared anonymous mapping.
- Comparing private and shared buffers after `fork`.
- Observing copy-on-write behavior for private mappings.
- Using `mprotect` to remove write permissions.
- Releasing mappings with `munmap`.

The second part reworks the Mandelbrot program from Lab 2 to use processes instead of threads. Work is again distributed by rows, but now the synchronization data must live in shared memory because separate processes do not naturally share an address space.

Two process-based Mandelbrot versions are included:

- `mandel-fork-sema.cpp`: stores POSIX semaphores in an anonymous shared memory mapping created with `mmap`. Child processes compute rows and use the shared semaphores to print in order.
- `mandel-fork-nosema.cpp`: avoids semaphores by letting each child write computed rows into a shared two-dimensional buffer. The parent waits for all children and then prints the completed buffer in order.

The report explains that thread-based implementations are generally expected to be faster than process-based implementations because threads are lighter to create, cheaper to context switch, and share memory by default. The no-semaphore process version trades extra shared-memory usage for simpler synchronization, since each child writes to a distinct row and the parent handles final output after all children finish.

## Notes

- The reports are included as `OS01_rep.pdf`, `OS02_rep.pdf`, and `OS03_rep.pdf`.
- Only the requested C++ source files are included in `codes/`.
- Some Mandelbrot files depend on support files from the original lab environment, such as `mandel-lib.h` and related library code.
- Lab 3 also discusses an `mmap.c` exercise in the report, but this repository upload currently includes only the requested `.cpp` files.

