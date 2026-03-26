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
#include <sys/queue.h>

pthread_mutex_t mutex;
pthread_cond_t cond;

struct process {
	char name[30];
	int deadline; // Até quando o processo tem que acabar
	int t0; // Quando o processo entrou
	double dt; // Quanto tempo real deve ser usado
};
char current[30];

// Código inspirado em https://stackoverflow.com/questions/78153121/how-can-i-make-a-program-run-for-a-given-amount-of-time-on-the-cpu-in-c
// Isso daqui deve ser uma lista com o nome do processo e o quantum
// Quem deve ficar responsável por ver se o quantum passou é essa thread, e não o escalonador
void* dummy_thread(void* arguments) {
	struct process* p = (struct process*) arguments;
	double quantum = 0.95;


	struct timespec start, now;


	while (p->dt > 0) {
		pthread_mutex_lock(&mutex);
		while (strcmp(p->name, current))
			pthread_cond_wait(&cond, &mutex);
		pthread_mutex_unlock(&mutex);
		double elapsed = 0;

		pthread_mutex_lock(&mutex);
		while(elapsed < quantum && p->dt > 0){
			clock_gettime(CLOCK_MONOTONIC, &start);
			// trabalho artificial (evita otimização)
			volatile double x = log10(p->dt + 1.0);
			(void)x;

			clock_gettime(CLOCK_MONOTONIC, &now);
			elapsed +=(now.tv_sec - start.tv_sec)+(now.tv_nsec - start.tv_nsec) / 1e9;
			p->dt -= (now.tv_sec - start.tv_sec)+(now.tv_nsec - start.tv_nsec) / 1e9;
		}

		if (p->dt < 0){
			printf("*** O processo %s acabou.\n", p->name);
			pthread_mutex_unlock(&mutex);
			break;
		}
		pthread_cond_wait(&cond,&mutex);
		pthread_mutex_unlock(&mutex);

	}

	return NULL;
}

int round_robin(struct process processes[], int num_processes){
	pthread_t threads[num_processes];
	int ready_processes = num_processes;
	struct timespec start, now;
	clock_gettime(CLOCK_MONOTONIC, &start);


	for (int i = 0; i < num_processes; i++) {
		printf("In main: Creating thread %d.\n", i);
		pthread_create(&threads[i], NULL, dummy_thread, &processes[i]);
	}

	int process_index = 0;

	// Nem sei o que tô fazendo, mas sinto que é algo assim
	while(ready_processes){
		pthread_mutex_lock(&mutex);
		process_index = (process_index+1)%ready_processes;
		strcpy(current, processes[process_index].name);
		printf("Rodando o processo %s\n",current);
		printf("\t Tempo restante: %lf\n", processes[process_index].dt);
		pthread_cond_broadcast(&cond);
		pthread_mutex_unlock(&mutex);
	}

	// Precisa-se ver se a thread já finalizou (aí complica um pouco :c)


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
		fscanf(trace, "%s %d %d %lf",
				processes[i].name,
				&processes[i].deadline,
				&processes[i].t0,
				&processes[i].dt);

	}
	fclose(trace);
	for(int i = 0; i < num_processes; i ++){
				printf("dt: %lf\n ",processes[i].dt);
	}

	// SHORTEST JOB FIRST ------------------------------------------------------------------------------------------
	qsort(processes, num_processes, sizeof(struct process), compare_processes_by_dt);
	//queue ready, running, blocked;

	//shortest_job_first(processes, num_processes);
	round_robin(processes,num_processes);




	fclose(result);
	return 0;
}
