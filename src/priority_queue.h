#include "scheduler.h"

priority_queue *create_pq(int capacity, compare_func comp);

void swap(struct process **a, struct process **b);

void sift_up(priority_queue *pq, int idx);

void sift_down(priority_queue *pq, int idx);

void rebuild_heap(priority_queue *pq);

void push_pq(priority_queue *pq, struct process *p);

struct process *pop_pq(priority_queue *pq);

void destroy_pq(priority_queue *pq);
