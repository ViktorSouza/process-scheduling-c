This file explains how to compile and execute both programs developed (imesh and the scheduler simulator).

In order to guarantee the proper operation, please make sure you have the
following libraries installed on your GNU/Linux system:

For imesh: GNU readline and GNU history. On Debian or similar distributions, install them by running: 

``` bash
sudo apt-get install libreadline-dev
```

For the scheduler: POSIX threads (pthreads). You can install it by running: 

``` bash
sudo apt-get install libc6-dev
```

# Compilation

The compilation process should create two distinct executables. A simple way to do that is by using the provided Makefile.

``` bash
make
```

If you want to compile manually, please use the following commands:

For imesh: 

``` bash
gcc imesh.c -o imesh -lreadline
```

For the scheduler: 
``` bash
gcc ep1.c -o ep1 -lpthread -lm
```

# Execution

## imesh

The shell allows users to interact with the system and the invocation of the
scheduler simulator.

``` bash
./imesh
```

## Scheduler

The simulator can be executed directly or from within imesh by running the
following command:

``` bash
./ep1 <id_escalonador> <arquivo_trace> <arquivo_saida>
```

Where <id_escalonador> can be:

- 1 - Shortest Job First (SJF);
- 2 - Round Robin (RR);
- 3 - Priority Scheduling (Deadline);
