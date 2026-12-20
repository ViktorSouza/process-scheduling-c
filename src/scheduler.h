#include <pthread.h>

#ifndef SCHEDULER_H
#define SCHEDULER_H
enum States
{
	RUNNING,
	READY,
	FINISHED
};

struct process
{
	char name[50];
	int deadline; // Até quando o processo tem que acabar
	int t0;		  // Quando o processo entrou
	double dt;	  // Quanto tempo real deve ser usado
	enum States state;
	pthread_t thread_id;
	int cpu_id;
	double quantum;
	double finished_time;
	double last_ready_entry;
};

// Visto em https://stackoverflow.com/questions/1591361/understanding-typedefs-for-function-pointers-in-c
typedef int (*compare_func)(const void *a, const void *b);
typedef struct
{
	struct process **data;
	int size;
	int capacity;
	compare_func compare; // Similar ao qsort, que usa uma função dessa forma para ordernar

} priority_queue;

struct creator_args
{
	priority_queue *entrada;
	priority_queue *ready;
	struct timespec *sim_start;
};

#endif
