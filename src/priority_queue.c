#include "scheduler.h"
#include <stdlib.h>
#include <time.h>
#include <pthread.h>
#include <sched.h>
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
    struct process *temp = *a;
    *a = *b;
    *b = temp;
}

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