#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
// Aparentemente, precisa-se disso para o CLOCK_MONOTONIC funcionar.
#define _GNU_SOURCE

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
#include <sched.h>



pthread_mutex_t mutex;
pthread_cond_t cond;
pthread_cond_t escalonador;
enum States {RUNNING, READY,FINISHED};

struct process {
	char name[30];
	int deadline; // Até quando o processo tem que acabar
	int t0; // Quando o processo entrou
	double dt; // Quanto tempo real deve ser usado
	enum States state;
	pthread_t thread_id;
	double quantum;
	double finished_time;
};
char current[30];
double quantum = 0.8;

// Código inspirado em https://stackoverflow.com/questions/78153121/how-can-i-make-a-program-run-for-a-given-amount-of-time-on-the-cpu-in-c
// Isso daqui deve ser uma lista com o nome do processo e o quantum
// Quem deve ficar responsável por ver se o quantum passou é essa thread, e não o escalonador
// OPA, ACHO QUE É MELHOR SIMULAR A VIDA REAL, NÉ? QUE TAL O ESCALONADOR CUIDAR DISSO?
void* dummy_thread(void* arguments) {
	struct process* p = (struct process*) arguments;

	struct timespec start, now;


	while (p->dt > 0) {

		pthread_mutex_lock(&mutex);
		while (strcmp(p->name, current))
			pthread_cond_wait(&cond, &mutex);

		while(p->quantum>0 && p->dt > 0){
			clock_gettime(CLOCK_MONOTONIC, &start);
			// trabalho artificial
			for(int i = 0; i < 1000; i ++) {
				volatile double x = log10(p->dt + 1.0);
			}

			clock_gettime(CLOCK_MONOTONIC, &now);
			p->quantum -=(now.tv_sec - start.tv_sec)+(now.tv_nsec - start.tv_nsec) / 1e9;
			p->dt -= (now.tv_sec - start.tv_sec)+(now.tv_nsec - start.tv_nsec) / 1e9;
		}

		if (p->dt < 0){
			printf("*** O processo %s acabou.\n", p->name);
			pthread_cond_signal(&escalonador);
			pthread_mutex_unlock(&mutex);
			break;

		}
		pthread_cond_signal(&escalonador);
		pthread_cond_wait(&cond,&mutex);
		pthread_mutex_unlock(&mutex);

	}

	return NULL;
}

struct queue {
	struct process* value;
	struct queue *next; 
};


void add_to_queue(struct queue **queue, struct process* value) {
	struct queue *new_value = malloc(sizeof(struct queue));
	if (new_value == NULL) return;

	new_value->value = value;
	new_value->next = NULL;

	// Caso fila vazia
	if (*queue == NULL) {
		*queue = new_value;
		return;
	}

	struct queue *current = *queue;
	while (current->next != NULL) {
		current = current->next;
	}

	current->next = new_value;
}


struct process* pop_from_queue(struct queue **queue) {
	if (*queue == NULL) {
		return NULL;
	}

	struct queue *temp = *queue;

	struct process* value = temp->value;

	*queue = temp->next;

	free(temp);

	return value;
}

// Coloquei como variáveis globais (o que faz sentido, né?... ou não?)
struct queue* entrada = NULL;
struct queue* ready = NULL;
// Aqui, mudei de running (um só) para uma array de núcleos (core/kernel/основной/πυρήνας)
struct process** running_on_core = NULL;
int processos_finalizados = 0;
int total_preempcoes = 0;

int round_robin(int num_cores,struct process processes[], int num_processes) {
	// TODO implementar o negócio de usar vários núcleos	
	running_on_core =  malloc(num_cores * sizeof(*processes));
	struct timespec sim_start, sim_now;

	// Adiciona todos os processos na fila de entrada (com o nome waiting)
	for (int i = 0; i < num_processes; i++) {
		add_to_queue(&entrada, &processes[i]);
	}

	// Timestamp do início da simulação
	clock_gettime(CLOCK_MONOTONIC, &sim_start);

	while (processos_finalizados < num_processes) {
		pthread_mutex_lock(&mutex);

		// Atualiza o relógio e move quem "chegou" para a fila "ready"
		clock_gettime(CLOCK_MONOTONIC, &sim_now);
		double tempo_atual = (sim_now.tv_sec - sim_start.tv_sec) + 
			(sim_now.tv_nsec - sim_start.tv_nsec) / 1e9;

		while (entrada != NULL && entrada->value->t0 <= tempo_atual) {
			struct process* p = pop_from_queue(&entrada);

			// Cria a thread apenas quando o processo "chega"
			pthread_create(&p->thread_id, NULL, dummy_thread, p);
			cpu_set_t cpuset;
			CPU_ZERO(&cpuset);
			CPU_SET(0, &cpuset);
			pthread_setaffinity_np(p->thread_id, sizeof(cpu_set_t), &cpuset);

			add_to_queue(&ready, p);
			printf("[%.2fs] Processo %s chegou.\n", tempo_atual, p->name);
		}

		// Se não tem ninguém rodando ou o processo acabou ou não tem mais quantum
		// Nesse caso, temos que atualizar o running para (se para todo)
		// Ou seja, temos que criar uma função parecida com get_available_core, que retorna null se n tiver (resolveu o primeiro caso)
		// ******
		// Pensei melhor, e seria mais fácil criar um loop, pois, dessa forma, podemos encontrar cada processo que satisfaz pelo menos um desses requisitos :D
		//
		// Agora, falta fazer outras coisas: o running não pode ser do jeito que está, pois temos que mandar mais de um processo rodar ao mesmo tempo!
		for(int i = 0; i < num_cores; i++){
			struct process* running = running_on_core[i];
			if(running == NULL || running->quantum <= 0 || running->dt <= 0){
				if (running != NULL) {
					if (running->dt <= 0) {
						processos_finalizados++;
						// TODO escrever no result.txt (ou em qualquer arquivo que o usuário passou)
					} else {
						// Opa, uma preempção
						printf("Preempção do %s em %lf\n", current,tempo_atual);
						total_preempcoes++;
						add_to_queue(&ready, running);
					}
				}

				running = pop_from_queue(&ready);
				// TODO colocar running na thread em que ela deve estar
				// TODO checar se essa lógica está correta
				if (running != NULL) {

					cpu_set_t cpuset;
					CPU_ZERO(&cpuset);
					CPU_SET(i, &cpuset);
					pthread_setaffinity_np(running->thread_id, sizeof(cpu_set_t), &cpuset);
					strcpy(current, running->name);
					running->quantum = 0.3;
				} else {
					//Nenhum processo pronto ainda
					strcpy(current, ""); 
				}
			}

		}
		pthread_cond_broadcast(&cond);

		// Se a CPU está ociosa, não espera a thread
		if (running != NULL) {
			pthread_cond_wait(&escalonador, &mutex);
		} else {
			pthread_mutex_unlock(&mutex);
			usleep(10000); // Espera 10ms antes de checar a entrada de novo (professor tinha citado algo parecido com isso)
			continue;
		}

		pthread_mutex_unlock(&mutex);
	}
	return total_preempcoes;
}


int compare_processes_by_dt(const void *a, const void *b){
	const struct process *s1 = a;
	const struct process *s2 = b;
	return (s1->dt > s2->dt) - (s1->dt < s2->dt);
}

int compare_t0(const void *a, const void *b) {
	struct process *p1 = (struct process *)a;
	struct process *p2 = (struct process *)b;
	return p1->t0 - p2->t0;
}


int shortest_job_first(struct process processes[], int num_processes){
	// Seguirá a mesma lógica do Round Robin (praticamente, esse é um Round Robin com quantum infinito)
	qsort(processes, num_processes, sizeof(struct process), compare_processes_by_dt);
	struct queue* entrada = NULL;
	struct queue* ready = NULL;
	struct process* running = NULL;
	struct timespec sim_start, sim_now;
	int processos_finalizados = 0;
	int total_preempcoes = 0;

	// Adiciona todos os processos na fila de entrada (com o nome waiting)
	for (int i = 0; i < num_processes; i++) {
		add_to_queue(&entrada, &processes[i]);
	}

	// Timestamp do início da simulação
	clock_gettime(CLOCK_MONOTONIC, &sim_start);

	while (processos_finalizados < num_processes) {
		pthread_mutex_lock(&mutex);

		// Atualiza o relógio e move quem "chegou" para a fila "ready"
		clock_gettime(CLOCK_MONOTONIC, &sim_now);
		double tempo_atual = (sim_now.tv_sec - sim_start.tv_sec) + 
			(sim_now.tv_nsec - sim_start.tv_nsec) / 1e9;

		while (entrada != NULL && entrada->value->t0 <= tempo_atual) {
			struct process* p = pop_from_queue(&entrada);

			// Cria a thread apenas quando o processo "chega"
			pthread_create(&p->thread_id, NULL, dummy_thread, p);
			cpu_set_t cpuset;
			CPU_ZERO(&cpuset);
			CPU_SET(0, &cpuset);
			pthread_setaffinity_np(p->thread_id, sizeof(cpu_set_t), &cpuset);

			add_to_queue(&ready, p);
			printf("[%.2fs] Processo %s chegou.\n", tempo_atual, p->name);
		}

		if (running == NULL || running->quantum <= 0 || running->dt <= 0) {
			if (running != NULL) {
				if (running->dt <= 0) {
					processos_finalizados++;
					// TODO escrever no result.txt (ou em qualquer arquivo que o usuário passou)
				} else {
					// Opa, uma preempção
					printf("Preempção do %s em %lf\n", current,tempo_atual);
					total_preempcoes++;
					add_to_queue(&ready, running);
				}
			}

			running = pop_from_queue(&ready);
			if (running != NULL) {
				strcpy(current, running->name);
				running->quantum = 0.3;
			} else {
				//Nenhum processo pronto ainda
				strcpy(current, ""); 
			}
		}

		pthread_cond_broadcast(&cond);

		// Se a CPU está ociosa, não espera a thread
		if (running != NULL) {
			pthread_cond_wait(&escalonador, &mutex);
		} else {
			pthread_mutex_unlock(&mutex);
			usleep(10000); // Espera 10ms antes de checar a entrada de novo (professor tinha citado algo parecido com isso)
			continue;
		}

		pthread_mutex_unlock(&mutex);
	}
	return total_preempcoes;
}




int main(int argc, char* argv[]){

	int num_processes = atoi(argv[1]);
	char *trace_path = argv[2];
	char *result_path = argv[3];

	pthread_mutex_init(&mutex,NULL);
	pthread_cond_init(&cond,NULL);
	pthread_cond_init(&escalonador,NULL);

	FILE* trace  = fopen(trace_path, "r");
	FILE* result  = fopen(result_path, "w");
	struct process* processes = (struct process*) malloc(num_processes* sizeof(*processes));


	for(int i = 0; i < num_processes; i ++){
		fscanf(trace, "%s %d %d %lf",
				processes[i].name,
				&processes[i].deadline,
				&processes[i].t0,
				&processes[i].dt);
		processes[i].state = READY;

	}
	fclose(trace);
	for(int i = 0; i < num_processes; i ++){
		printf("dt: %lf\n ",processes[i].dt);
	}

	// SHORTEST JOB FIRST ------------------------------------------------------------------------------------------
	//qsort(processes, num_processes, sizeof(struct process), compare_processes_by_dt);
	qsort(processes,num_processes,sizeof(struct process),compare_t0);
	//queue ready, running, blocked;

	//shortest_job_first(processes, num_processes);
	int num_cores = sysconf(_SC_NPROCESSORS_ONLN);
	round_robin(num_cores,processes,num_processes);




	fclose(result);
	return 0;
}
