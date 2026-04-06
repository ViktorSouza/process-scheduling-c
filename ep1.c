#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
// Aparentemente, precisa-se disso para o CLOCK_MONOTONIC funcionar.
#define _GNU_SOURCE

#include "./ep1.h"
#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <math.h>
#include <limits.h>
#include <time.h>
#include <pthread.h>
#include <sched.h>

pthread_mutex_t mutex;
pthread_cond_t cond;
pthread_cond_t escalonador;

// Não, não faz sentido ter aquelas duas como globais (waiting e ready).
struct process **running_on_core = NULL;
int processos_finalizados = 0;
int total_preempcoes = 0;
double tempo_atual_global;
#define EPSILON 0.001

int is_a_core_available(struct process **running_on_core, int num_cores)
{
	for (int i = 0; i < num_cores; i++)
	{
		if (running_on_core[i] == NULL)
		{
			return 1;
		}
	}
	return 0;
}

void handle_finish(FILE *result, int i, double tempo_final)
{
	struct process *p = running_on_core[i];
	if (p == NULL || p->cpu_id != i)
		return;

	printf("\033[0;31m[%.2fs] Processo %s acabou.\n\033[0m",
			tempo_final, running_on_core[i]->name);

	int tempo_final_int = (int)(tempo_final + 0.5);

	int cumpriu = (tempo_final_int <= p->deadline) ? 1 : 0;
	int clock_time = tempo_final_int - p->t0;

	fprintf(result, "%d %s %d %d\n",
			cumpriu,
			p->name,
			tempo_final_int,
			clock_time);

	p->cpu_id = -1;
	running_on_core[i] = NULL;
	processos_finalizados++;
}

// Para o algoritmo 1
int compare_processes_by_dt(const void *a, const void *b)
{
	const struct process *s1 = (struct process *)a;
	const struct process *s2 = (struct process *)b;
	return (s1->dt > s2->dt) - (s1->dt < s2->dt);
}

// Para a fila de entrada (armazena quem está por vir, em ordem crescente)
int compare_t0(const void *a, const void *b)
{
	struct process *p1 = (struct process *)a;
	struct process *p2 = (struct process *)b;
	return (p1->t0 > p2->t0) - (p1->t0 < p2->t0);
}

int compare_round_robin(const void *a, const void *b)
{
	struct process *p1 = (struct process *)a;
	struct process *p2 = (struct process *)b;
	if (p1->last_ready_entry < p2->last_ready_entry)
		return -1;
	if (p1->last_ready_entry > p2->last_ready_entry)
		return 1;
	return 0;
}

int compare_priority(const void *a, const void *b)
{
	struct process *p1 = (struct process *)a;
	struct process *p2 = (struct process *)b;

	double folga1 = p1->deadline - tempo_atual_global - p1->dt;
	double folga2 = p2->deadline - tempo_atual_global - p2->dt;

	// Menor folga = maior prioridade (topo do min-heap)
	if (folga1 < folga2)
		return -1;
	if (folga1 > folga2)
		return 1;
	return 0;
}

priority_queue *create_pq(int capacity, compare_func comp)
{
	priority_queue *pq = malloc(sizeof(priority_queue));
	pq->data = malloc(sizeof(struct process *) * capacity);
	pq->size = 0;
	pq->capacity = capacity;
	pq->compare = comp;

	return pq;
}

void swap(struct process **a, struct process **b)
{
	// Troca os ponteiros: a aponta para o que b aponta, e vice-versa.
	struct process *temp = *a;
	*a = *b;
	*b = temp;
}

// Parece estranho, mas o termo correto e sift_up, e não sift_down :D
// https://www.vocabulary.com/dictionary/sift
void sift_up(priority_queue *pq, int idx)
{
	// Enquanto não "subiu" o suficiente
	// TODO usar o compare_func
	while (idx > 0 && pq->compare(pq->data[idx], pq->data[(idx - 1) / 2]) < 0)
	{
		swap(&pq->data[idx], &pq->data[(idx - 1) / 2]);
		idx = (idx - 1) / 2;
	}
}

void sift_down(priority_queue *pq, int idx)
{
	// TODO usar o compare_func
	int smallest = idx;
	// Filho esquerdo na árvore
	int left = 2 * idx + 1;
	// Filho direito na árvore
	int right = 2 * idx + 2;

	if (left < pq->size && pq->compare(pq->data[left], pq->data[smallest]) < 0)
		smallest = left;
	if (right < pq->size && pq->compare(pq->data[right], pq->data[smallest]) < 0)
		smallest = right;

	if (smallest != idx)
	{
		swap(&pq->data[idx], &pq->data[smallest]);
		sift_down(pq, smallest);
	}
}

void rebuild_heap(priority_queue *pq)
{
	// Sla, acho que deve ser assim
	for (int i = pq->size / 2 - 1; i >= 0; i--)
	{
		sift_down(pq, i);
	}
}

void push_pq(priority_queue *pq, struct process *p)
{
	if (pq->size >= pq->capacity)
		return;
	pq->data[pq->size] = p;
	sift_up(pq, pq->size);
	pq->size++;
}

struct process *pop_pq(priority_queue *pq)
{
	if (pq->size == 0)
		return NULL;
	struct process *min = pq->data[0];
	pq->data[0] = pq->data[pq->size - 1];
	pq->size--;
	sift_down(pq, 0);
	return min;
}

void destroy_pq(priority_queue *pq)
{
	free(pq->data);
	free(pq);
}

// Código inspirado em https://stackoverflow.com/questions/78153121/how-can-i-make-a-program-run-for-a-given-amount-of-time-on-the-cpu-in-c
// Isso daqui deve ser uma lista com o nome do processo e o quantum
// Quem deve ficar responsável por ver se o quantum passou é essa thread, e não o escalonador
// OPA, ACHO QUE É MELHOR SIMULAR A VIDA REAL, NÉ? QUE TAL O ESCALONADOR CUIDAR DISSO?
void *dummy_thread(void *arguments)
{
	struct process *p = (struct process *)arguments;
	struct timespec start, now;

	while (p->dt > 0)
	{
		pthread_mutex_lock(&mutex);

		// Só sai daqui quando o escalonador colocar este processo em um core
		while (p->cpu_id < 0 || p->cpu_id >= sysconf(_SC_NPROCESSORS_ONLN) ||
				running_on_core[p->cpu_id] != p)
		{
			pthread_cond_wait(&cond, &mutex);
		}

		while (p->quantum > 0 && p->dt > 0)
		{
			// Copia o estado atual protegido
			int cpu = p->cpu_id;

			clock_gettime(CLOCK_MONOTONIC, &start);

			pthread_mutex_unlock(&mutex); // libera para o escalonador e outras threads

			for (int i = 0; i < 2000; i++)
			{
				volatile double x = log10(p->dt + 1.0);
			}

			pthread_mutex_lock(&mutex); // volta para atualizar dados

			clock_gettime(CLOCK_MONOTONIC, &now);
			double delta = (now.tv_sec - start.tv_sec) +
				(now.tv_nsec - start.tv_nsec) / 1e9;

			p->quantum -= delta;
			if (p->quantum < 0)
				p->quantum = 0; // limitar para valores não negativos

			p->dt -= delta;

			// Checa se o escalonador removeu a dummy do core durante o processamento
			if (cpu != p->cpu_id ||
					cpu < 0 ||
					cpu >= sysconf(_SC_NPROCESSORS_ONLN) ||
					running_on_core[cpu] != p)
				break;
		}

		// Avisa o escalonador que parou
		pthread_cond_signal(&escalonador);

		// Se ainda tem trabalho, o loop recomeça e a thread volta a esperar no cond_wait inicial
		pthread_mutex_unlock(&mutex);
	}

	return NULL;
}

int needs_reschedule(struct process *p, priority_queue *ready, int algo_tipo)
{
	if (p == NULL){

		printf("Invalido\n");
		return 0;
	}

	switch (algo_tipo)
	{
		case 1:
			return p == NULL || p->dt <= 0;
		case 2:
			return p == NULL || p->quantum <= 0 || p->dt <= 0;
		case 3:
			if (p == NULL || p->dt <= 0)
				return 1;
			if (p->quantum <= 0)
				return 1;

			// Só checa preempção por prioridade se a thread realmente rodou um pouco
			if (tempo_atual_global - p->last_ready_entry < 0.05)
				return 0;

			if (ready->size > 0)
			{
				struct process *melhor = ready->data[0];
				if (compare_priority(melhor, p) < 0)
					return 1;
			}
			return 0;
		default:
			return 0;
	}
}

void handle_preemption(priority_queue *ready, int i, double tempo_atual, int algo_tipo)
{
	// Opa, uma preempção
	// Vale destacar que, se só existir um processo existente, ele será movido para a fila de prontos e, logo em seguida, será colocado na fila de execução novamente
	// printf("Opa, uma preempção!\n");
	switch (algo_tipo)
	{
		case 1:
			break; // Não tem preempção
		case 2:
			// printf("[%.2fs] Preempção do %s\n",
			// tempo_atual,
			// running_on_core[i]->name);
			//  Tira o núcleo dele
			running_on_core[i]->cpu_id = -1;
			running_on_core[i]->last_ready_entry = tempo_atual;

			total_preempcoes++;
			push_pq(ready, running_on_core[i]);
			running_on_core[i] = NULL;
			break;
		case 3:
			// printf("[%.2fs] Preempção do %s\n",
			// tempo_atual,
			// running_on_core[i]->name);
			//  Tira o núcleo dele
			running_on_core[i]->cpu_id = -1;
			running_on_core[i]->last_ready_entry = tempo_atual;

			total_preempcoes++;
			push_pq(ready, running_on_core[i]);
			running_on_core[i] = NULL;
			break;
		default:
			break;
	}
}

struct creator_args
{
	priority_queue *entrada;
	priority_queue *ready;
	struct timespec *sim_start;
};

void check_arrivals(priority_queue *entrada, priority_queue *ready, double tempo_atual)
{
	// usei um cheat (acessei a PQ sem usar as funções) pq era mais fácil :D
	while (entrada->size > 0 && entrada->data[0]->t0 <= tempo_atual)
	{
		struct process *p = pop_pq(entrada);
		// cria a thread apenas quando o processo "chega"
		pthread_create(&p->thread_id, NULL, dummy_thread, p);
		push_pq(ready, p);
		printf("\033[1;32m[%.2fs] Processo %s chegou.\033[0m\n", tempo_atual, p->name);
	}
}

void *handle_arriving_processes(void *arg)
{
	struct creator_args *args = (struct creator_args *)arg;
	priority_queue *entrada = args->entrada;
	priority_queue *ready = args->ready;
	struct timespec sim_start = *args->sim_start;

	while (entrada->size > 0)
	{
		struct process *proximo = entrada->data[0];

		// Pega o tempo absoluto de chegada do próximo processo
		struct timespec abs_time = sim_start;
		abs_time.tv_sec += proximo->t0;

		// A mimir até o momento exato de chegada
		clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &abs_time, NULL);

		pthread_mutex_lock(&mutex);

		struct timespec sim_now;
		clock_gettime(CLOCK_MONOTONIC, &sim_now);
		double tempo_atual = (sim_now.tv_sec - sim_start.tv_sec) +
			(sim_now.tv_nsec - sim_start.tv_nsec) / 1e9;

		check_arrivals(entrada, ready, tempo_atual);

		// acorda o escalonador
		pthread_cond_signal(&escalonador);
		pthread_mutex_unlock(&mutex);
	}

	// Sinaliza que não vai ter mais processos chegando
	pthread_mutex_lock(&mutex);
	pthread_cond_signal(&escalonador);
	pthread_mutex_unlock(&mutex);

	return NULL;
}

void schedule_next(priority_queue *ready, int i, int algo_tipo, double tempo_atual)
{
	switch (algo_tipo)
	{
		case 1:
			if (running_on_core[i] == NULL)
			{
				struct process *next = pop_pq(ready);
				// Achou um núcleo livre!
				if (next != NULL)
				{
					next->quantum = INT_MAX;
					running_on_core[i] = next;
					next->cpu_id = i;
				}
			}
			break;

		case 2:
			if (running_on_core[i] == NULL)
			{
				struct process *next = pop_pq(ready);
				// Achou um núcleo livre!
				if (next != NULL)
				{
					next->quantum = 0.5;
					running_on_core[i] = next;
					next->cpu_id = i;
				}
			}
			break;
		case 3:
			if (running_on_core[i] == NULL)
			{
				struct process *next = pop_pq(ready);
				// Achou um núcleo livre!
				if (next != NULL)
				{
					double folga = next->deadline - tempo_atual - next->dt;
					if (folga > 5)
						next->quantum = 5;
					else if (folga > 0)
						next->quantum = folga;
					else
						next->quantum = 0.5; // deadline perdido, mas tenta terminar mesmo assim (mas com menos tempo, já que né....)
					running_on_core[i] = next;
					next->cpu_id = i;
				}
			}
			break;
	}

	if (running_on_core[i] != NULL)
	{
		cpu_set_t cpuset;
		CPU_ZERO(&cpuset);
		CPU_SET(i, &cpuset);
		pthread_setaffinity_np(running_on_core[i]->thread_id, sizeof(cpu_set_t), &cpuset);
	}
}

// CONSEGUI UNIFICAR OS DOIS. É OS GURI, NÃO ADIANTA
int init_simulation(int num_cores, struct process processes[], int num_processes, FILE *result, int algo_tipo)
{
	printf("Iniciando simulação com %d processos\n", num_processes);
	running_on_core = malloc(num_cores * sizeof(struct process *));
	for (int i = 0; i < num_cores; i++)
		running_on_core[i] = NULL;

	compare_func cmp_ready;

	if (algo_tipo == 1)
		cmp_ready = compare_processes_by_dt;
	else if (algo_tipo == 2)
		cmp_ready = compare_round_robin;
	else if (algo_tipo == 3)
		cmp_ready = compare_priority;
	else
		cmp_ready = compare_processes_by_dt;

	priority_queue *entrada = create_pq(num_processes, compare_t0);
	priority_queue *ready = create_pq(num_processes, cmp_ready);

	struct timespec sim_start, sim_now;

	// Adiciona todos os processos na fila de entrada (com o nome waiting)
	for (int i = 0; i < num_processes; i++)
	{
		push_pq(entrada, &processes[i]);
	}

	// A thread que vai ficar responsável pela chegada dos processos

	// Timestamp do início da simulação
	clock_gettime(CLOCK_MONOTONIC, &sim_start);

	struct creator_args args = {entrada, ready, &sim_start};
	pthread_t creator_thread;
	pthread_create(&creator_thread, NULL, handle_arriving_processes, &args);

	while (processos_finalizados < num_processes)
	{
		pthread_mutex_lock(&mutex);

		// Atualiza o relógio e move quem "chegou" para a fila "ready"
		clock_gettime(CLOCK_MONOTONIC, &sim_now);
		double tempo_atual = (sim_now.tv_sec - sim_start.tv_sec) +
			(sim_now.tv_nsec - sim_start.tv_nsec) / 1e9;
		// check_arrivals(entrada, ready, tempo_atual); // Não precisa saber o tipo de algoritmo pois é igual para todos

		tempo_atual_global = tempo_atual;
		if (algo_tipo == 3)
			rebuild_heap(ready); // Apenas para não ser inútil

		// Se não tem ninguém rodando ou o processo acabou ou não tem mais quantum
		// Nesse caso, temos que atualizar o running para (se para todo)
		for (int i = 0; i < num_cores; i++)
		{
			struct process *p = running_on_core[i];

			if (p != NULL && needs_reschedule(p, ready, algo_tipo))
			{
				// Handle preemption
				if (p->dt <= 0)
				{
					handle_finish(result,i, tempo_atual);
				}
				else
				{
					handle_preemption(ready, i, tempo_atual, algo_tipo);
				}

				schedule_next(ready, i, algo_tipo, tempo_atual);
			}
			else if (p == NULL)
			{
				// núcleo livre → tentar escalar alguém
				schedule_next(ready, i, algo_tipo, tempo_atual);
			}
		}

		pthread_cond_broadcast(&cond);

		// Percebi que, sempre dava deadlock no último, aí saquei que poderia ser isso...
		if (processos_finalizados >= num_processes)
		{
			pthread_mutex_unlock(&mutex);
			break;
		}

		// pthread_cond_wait(&escalonador, &mutex);

		pthread_mutex_unlock(&mutex);
	}
	fprintf(result, "%d\n", total_preempcoes);

	free(running_on_core);
	destroy_pq(entrada);
	destroy_pq(ready);

	pthread_join(creator_thread, NULL);
	for (int i = 0; i < num_processes; i++)
	{
		pthread_join(processes[i].thread_id, NULL);
	}

	return total_preempcoes;
}

int main(int argc, char *argv[])
{
	// Gostei muito de fazer este EP. Durante a metade da implementação, percebi que todos os três algoritmos poderiam ser escritos como se fossem "um só", onde poucas coisas mudavam na implementação, o que explodiu a minha cabeça. :O
	// Além disso, usei ativamente o Git, o que, depois, permitiu que eu visse a evolução e a rápida virada de chave (no início, eu evoluí pouco, mas chegou uma hora que o código mudava rapidamente em poucos minutos, que foi no dia 30 de Maço, por exemplo :D)
	// Caso queira ver, aqui está o repositório:
	// TODO colocar o link do repositório aqui

	int algo_tipo = atoi(argv[1]);
	char *trace_path = argv[2];
	char *result_path = argv[3];

	pthread_mutex_init(&mutex, NULL);
	pthread_cond_init(&cond, NULL);
	pthread_cond_init(&escalonador, NULL);

	FILE *trace = fopen(trace_path, "r");
	FILE *result = fopen(result_path, "w");

	if (result == NULL)
	{
		perror("fopen result");
		exit(1);
	}
	// CONTAR QUANTOS PROCESSOS EXISTEM

	int num_processes = 0;
	char c;
	// Conta as quebras de linha
	while ((c = fgetc(trace)) != EOF)
	{
		if (c == '\n')
			num_processes++;
	}
	rewind(trace); // Volta para o início do arquivo para ler os dados depois

	// PAROU DE CONTAR QUANTOS ARQUIVOS EXISTEM

	struct process *processes = (struct process *)malloc(num_processes * sizeof(*processes));

	for (int i = 0; i < num_processes; i++)
	{
		fscanf(trace, "%s %d %d %lf",
				processes[i].name,
				&processes[i].deadline,
				&processes[i].t0,
				&processes[i].dt);
		processes[i].state = READY;
	}

	fclose(trace);

	for (int i = 0; i < num_processes; i++)
	{
		printf("dt: %lf, t0: %d\n", processes[i].dt, processes[i].t0);
	}

	int num_cores = sysconf(_SC_NPROCESSORS_ONLN);

	init_simulation(num_cores, processes, num_processes, result, algo_tipo);

	pthread_mutex_destroy(&mutex);
	pthread_cond_destroy(&cond);
	pthread_cond_destroy(&escalonador);
	free(processes);
	fclose(result);
	return 0;
}
