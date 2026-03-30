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
#include<limits.h>
#include <time.h>
#include <pthread.h>
#include <sched.h>



pthread_mutex_t mutex;
pthread_cond_t cond;
pthread_cond_t escalonador;
enum States {RUNNING, READY,FINISHED};

// Não, não faz sentido ter aquelas duas como globais (waiting e ready).
struct process** running_on_core = NULL;
int processos_finalizados = 0;
int total_preempcoes = 0;

struct process {
	char name[30];
	int deadline; // Até quando o processo tem que acabar
	int t0; // Quando o processo entrou
	double dt; // Quanto tempo real deve ser usado
	enum States state;
	pthread_t thread_id;
	int cpu_id;
	double quantum;
	double finished_time;
};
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
		while (running_on_core[p->cpu_id]!=p)
			pthread_cond_wait(&cond, &mutex);

		while(p->quantum > 0 && p->dt > 0) {
			pthread_mutex_unlock(&mutex); // libera para o escalonador fazer as coisas dele

			clock_gettime(CLOCK_MONOTONIC, &start);
			for(int i = 0; i < 1000; i++) {
				volatile double x = log10(p->dt + 1.0);
			}
			clock_gettime(CLOCK_MONOTONIC, &now);

			double delta = (now.tv_sec - start.tv_sec) + (now.tv_nsec - start.tv_nsec) / 1e9;

			pthread_mutex_lock(&mutex); // aqui retorna para atualizar os dados
			p->quantum -= delta;
			p->dt -= delta;
		}

		if (p->dt <= 0){
			printf("*** O processo %s acabou.\n", p->name);
			pthread_cond_signal(&escalonador);
			pthread_mutex_unlock(&mutex);
			break;

		}
		pthread_cond_signal(&escalonador);
		// TODO adicionar while aqui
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
	if (*queue == NULL) return NULL;
	struct queue *temp = *queue;
	struct process* value = temp->value;
	*queue = temp->next;
	free(temp);
	return value;
}
int is_a_core_available(struct process** running_on_core, int num_cores){
	for(int i = 0; i < num_cores; i++){
		if(running_on_core[i]==NULL){
			return 1;
		}
	}
	return 0;
}


int round_robin(int num_cores, struct process processes[], int num_processes, FILE* result) {
	// TODO implementar o negócio de usar vários núcleos    

	struct queue* entrada = NULL;
	struct queue* ready = NULL;
	// Aqui, mudei de running (um só) para uma array de núcleos (core/kernel/основной/πυρήνας)
	running_on_core = malloc(num_cores * sizeof(struct process*));
	for (int i = 0; i < num_cores; i++) running_on_core[i] = NULL;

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
		for(int i = 0; i < num_cores; i++){

			if(running_on_core[i] == NULL || running_on_core[i]->quantum <= 0 || running_on_core[i]->dt <= 0){
				if (running_on_core[i] != NULL) {
					if (running_on_core[i]->dt <= 0) {
						processos_finalizados++;
						int is_deadline_obedecida = (tempo_atual <= running_on_core[i]->deadline) ? 1 : 0;
						fprintf(result, "%d %s %lf %lf\n", 
								is_deadline_obedecida, 
								running_on_core[i]->name, 
								tempo_atual, 
								tempo_atual - running_on_core[i]->t0);

						running_on_core[i] = NULL;
						// TODO escrever no result.txt (ou em qualquer arquivo que o usuário passou)
					} else {
						// Opa, uma preempção
						// Vale destacar que, se só existir um processo existente, ele será movido para a fila de prontos e, logo em seguida, será colocado na fila de execução novamente.
						printf("Preempção do %s em %lf\n", 
								running_on_core[i]->name,
								tempo_atual);
						total_preempcoes++;
						add_to_queue(&ready, running_on_core[i]);
						running_on_core[i] = NULL;
					}
				}

				if (running_on_core[i] == NULL) {
					struct process* next = pop_from_queue(&ready);
					// Achou um núcleo livre!
					if(next!= NULL){
						next->cpu_id = i;
						next->quantum = 0.3;
						running_on_core[i] = next;

						cpu_set_t cpuset;
						CPU_ZERO(&cpuset);
						CPU_SET(i, &cpuset);
						pthread_setaffinity_np(running_on_core[i]->thread_id, sizeof(cpu_set_t), &cpuset);
					}
				}
			}
		}
		pthread_cond_broadcast(&cond);

		// Se a CPU está ociosa, não espera a thread
		int cores_ativos = 0;
		for(int i = 0; i < num_cores; i++) if(running_on_core[i] != NULL) cores_ativos++;

		if (cores_ativos > 0) {
			// TOOD adicionar while
			pthread_cond_wait(&escalonador, &mutex);
		} else {
			pthread_mutex_unlock(&mutex);
			usleep(10000); // Espera 10ms antes de checar a entrada de novo (professor tinha citado algo parecido com isso)
			continue;
		}

		pthread_mutex_unlock(&mutex);
	}
	fprintf(result, "%d\n", total_preempcoes);
	free(running_on_core);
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

// Visto em https://stackoverflow.com/questions/1591361/understanding-typedefs-for-function-pointers-in-c
typedef int (*compare_func)(const void *a, const void *b);
typedef struct {
	struct process **data;
	int size;
	int capacity;
	compare_func compare; // Similar ao qsort, que usa uma função dessa forma para ordernar

} priority_queue;

priority_queue* create_pq(int capacity,compare_func comp) {
	priority_queue *pq = malloc(sizeof(priority_queue));
	pq->data = malloc(sizeof(struct process*) * capacity);
	pq->size = 0;
	pq->capacity = capacity;
	pq->compare = comp;

	return pq;
}

void swap(struct process **a, struct process **b) {
	// Troca os ponteiros: a aponta para o que b aponta, e vice-versa.
	struct process *temp = *a;
	*a = *b;
	*b = temp;
}

// Parece estranho, mas o termo correto e sift_up, e não sift_down :D
// https://www.vocabulary.com/dictionary/sift
void sift_up(priority_queue *pq, int idx) {
	// Enquanto não "subiu" o suficiente
	// TODO usar o compare_func
	while (idx > 0 && pq->compare(pq->data[idx], pq->data[(idx - 1) / 2]) < 0) {
		swap(&pq->data[idx], &pq->data[(idx - 1) / 2]);
		idx = (idx - 1) / 2;
	}
}

void sift_down(priority_queue *pq, int idx) {
	// TODO usar o compare_func
	int smallest = idx;
	// Filho esquerdo na árvore
	int left = 2 * idx + 1;
	// Filho direito na árvore
	int right = 2 * idx + 2;

	if (left < pq->size && pq->compare(pq->data[left], pq->data[smallest])<0)
		smallest = left;
	if (right < pq->size && pq->compare(pq->data[right],pq->data[smallest])<0)
		smallest = right;

	if (smallest != idx) {
		swap(&pq->data[idx], &pq->data[smallest]);
		sift_down(pq, smallest);
	}
}

void push_pq(priority_queue *pq, struct process *p) {
	if (pq->size == pq->capacity) return; // Heap cheio :/
	pq->data[pq->size] = p;
	sift_up(pq, pq->size);
	pq->size++;
}

struct process* pop_pq(priority_queue *pq) {
	if (pq->size == 0) return NULL;
	struct process *min = pq->data[0];
	pq->data[0] = pq->data[pq->size - 1];
	pq->size--;
	sift_down(pq, 0);
	return min;
}

// SINTO QUE TEM MUITO CÓDIGO SE REPETINDO AQUI, VOU FATORAR
int shortest_job_first(int num_cores, struct process processes[], int num_processes, FILE* result){
	// Coloquei como variáveis globais (o que faz sentido, né?... ou não?)
	priority_queue* entrada = create_pq(num_processes, compare_t0);
	priority_queue* ready = create_pq(num_processes, compare_processes_by_dt);
	// Aqui, mudei de running (um só) para uma array de núcleos (core/kernel/основной/πυρήνας)
	running_on_core = malloc(num_cores * sizeof(struct process*));
	for (int i = 0; i < num_cores; i++) running_on_core[i] = NULL;

	struct timespec sim_start, sim_now;

	// Adiciona todos os processos na fila de entrada (com o nome waiting)
	for (int i = 0; i < num_processes; i++) {
		push_pq(entrada, &processes[i]);
	}

	// Timestamp do início da simulação
	clock_gettime(CLOCK_MONOTONIC, &sim_start);

	while (processos_finalizados < num_processes) {
		pthread_mutex_lock(&mutex);

		// Atualiza o relógio e move quem "chegou" para a fila "ready"
		clock_gettime(CLOCK_MONOTONIC, &sim_now);
		double tempo_atual = (sim_now.tv_sec - sim_start.tv_sec) + 
			(sim_now.tv_nsec - sim_start.tv_nsec) / 1e9;

		while (

				entrada->size > 0 && entrada->data[0]->t0 <= tempo_atual
		      ) {
			struct process* p = pop_pq(entrada);

			// Cria a thread apenas quando o processo "chega"
			pthread_create(&p->thread_id, NULL, dummy_thread, p);
			cpu_set_t cpuset;
			CPU_ZERO(&cpuset);
			CPU_SET(0, &cpuset);
			pthread_setaffinity_np(p->thread_id, sizeof(cpu_set_t), &cpuset);

			push_pq(ready, p);

			printf("[%.2fs] Processo %s chegou.\n", tempo_atual, p->name);
		}

		// Se não tem ninguém rodando ou o processo acabou ou não tem mais quantum
		for(int i = 0; i < num_cores; i++){

			if(running_on_core[i] == NULL || running_on_core[i]->quantum <= 0 || running_on_core[i]->dt <= 0){
				if (running_on_core[i] != NULL) {
					if (running_on_core[i]->dt <= 0) {
						processos_finalizados++;
						int is_deadline_obedecida = (tempo_atual <= running_on_core[i]->deadline) ? 1 : 0;
						fprintf(result, "%d %s %lf %lf\n", 
								is_deadline_obedecida, 
								running_on_core[i]->name, 
								tempo_atual, 
								tempo_atual - running_on_core[i]->t0);

						running_on_core[i] = NULL;
						// TODO escrever no result.txt (ou em qualquer arquivo que o usuário passou)
					} else {
						// Opa, uma preempção! AQUI NÃO PODE TER!!!!!!!!!
					}
				}

				if (running_on_core[i] == NULL) {
					struct process* next = pop_pq(ready);
					// Achou um núcleo livre!
					if(next!= NULL){
						next->cpu_id = i;
						next->quantum = INT_MAX;
						running_on_core[i] = next;

						cpu_set_t cpuset;
						CPU_ZERO(&cpuset);
						CPU_SET(i, &cpuset);
						pthread_setaffinity_np(running_on_core[i]->thread_id, sizeof(cpu_set_t), &cpuset);
					}
				}
			}
		}
		pthread_cond_broadcast(&cond);

		// Se a CPU está ociosa, não espera a thread
		int cores_ativos = 0;
		for(int i = 0; i < num_cores; i++) if(running_on_core[i] != NULL) cores_ativos++;

		if (cores_ativos > 0) {
			// TODO adicionar while aqui
			pthread_cond_wait(&escalonador, &mutex);
		} else {
			pthread_mutex_unlock(&mutex);
			usleep(10000); // Espera 10ms antes de checar a entrada de novo (professor tinha citado algo parecido com isso)
			continue;
		}

		pthread_mutex_unlock(&mutex);
	}
	fprintf(result, "%d\n", total_preempcoes);
	free(running_on_core);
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

	int num_cores = sysconf(_SC_NPROCESSORS_ONLN);
	shortest_job_first(num_cores,processes,num_processes,result);
	//round_robin(num_cores,processes,num_processes,result);




	fclose(result);
	return 0;
}
