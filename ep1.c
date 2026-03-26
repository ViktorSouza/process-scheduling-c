#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
// Aparentemente, precisa-se disso para o CLOCK_MONOTONIC funcionar.

#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <math.h>
#include <time.h>
#include <pthread.h>

pthread_mutex_t mutex;
pthread_cond_t cond;

struct process {
	char name[30];
	int deadline; // Até quando o processo tem que acabar
	int t0; // Quando o processo entrou
	int dt; // Quanto tempo real deve ser usado
};
char current[30];

// Código inspirado em https://stackoverflow.com/questions/78153121/how-can-i-make-a-program-run-for-a-given-amount-of-time-on-the-cpu-in-c
void* dummy_thread(void* arguments) {
	struct process* p = (struct process*) arguments;

	while (!strcmp(p->name, current))
	    pthread_cond_wait(&cond, &mutex);

	int seconds = p->dt;
	struct timespec start, now;

	clock_gettime(CLOCK_MONOTONIC, &start);

	while (1) {
		clock_gettime(CLOCK_MONOTONIC, &now);

		double elapsed =
			(now.tv_sec - start.tv_sec) +
			(now.tv_nsec - start.tv_nsec) / 1e9;

		if (elapsed >= seconds)
			break;

		// trabalho artificial (evita otimização)
		volatile double x = log10(elapsed + 1.0);
		(void)x;
	}
}

int round_robin(struct process processes[], int num_processes){
	
	pthread_t threads[num_processes];
	int thread_args[num_processes];
	int ready_processes = num_processes;
	double quantum = 0.4;

	for(int i = 0; i < num_processes; i ++){
		thread_args[i] = processes[i].dt;
	}

	for (int i = 0; i < num_processes; i++) {
		printf("In main: Creating thread %d.\n", i);
		pthread_create(&threads[i], NULL, dummy_thread, &thread_args[i]);
		printf("In main: Thread %d has ended.\n", i);
	}

	// Nem sei o que tô fazendo, mas sinto que é algo assim
	while(ready_processes){
		sleep(quantum);
	}


	return 0;
}



int compare_processes_by_dt(const void *a, const void *b){
	const struct process *s1 = a;
	const struct process *s2 = b;
	return (s1->dt > s2->dt) - (s1->dt < s2->dt);
}


int shortest_job_first(struct process processes[], int num_processes){

	pthread_t threads[num_processes];
	int thread_args[num_processes];

	for(int i = 0; i < num_processes; i ++){
		thread_args[i] = processes[i].dt;
	}

	for (int i = 0; i < num_processes; i++) {
		printf("In main: Creating thread %d.\n", i);
		pthread_create(&threads[i], NULL, dummy_thread, &thread_args[i]);
		pthread_join(threads[i], NULL);
		printf("In main: Thread %d has ended.\n", i);
	}
	return 0;
}




int main(int argc, char* argv[]){

	int num_processes = atoi(argv[1]);
	char *trace_path = argv[2];
	char *result_path = argv[3];

	FILE* trace  = fopen(trace_path, "r");
	FILE* result  = fopen(result_path, "w");
	struct process* processes = (struct process*) malloc(num_processes* sizeof(*processes));


	for(int i = 0; i < num_processes; i ++){
		fscanf(trace, "%s %d %d %d",
				processes[i].name,
				&processes[i].deadline,
				&processes[i].t0,
				&processes[i].dt);

	}
	fclose(trace);

	// SHORTEST JOB FIRST ------------------------------------------------------------------------------------------
	qsort(processes, num_processes, sizeof(struct process), compare_processes_by_dt);
	//queue ready, running, blocked;

	shortest_job_first(processes, num_processes);




	fclose(result);
	return 0;
}
