#ifndef RESTOCK_H
#define RESTOCK_H

#include <stdio.h>

typedef struct {
    int product_id;
    int qty;
} RestockRequest;

typedef struct {
    RestockRequest *items;
    int head, tail, size, capacity;
} Queue;

void initQueue(Queue *q);
void freeQueue(Queue *q);
void enqueueRestock(Queue *q, RestockRequest r);
RestockRequest dequeueRestock(Queue *q);
int saveRestockToFile(Queue *q, FILE *f);
int loadRestockFromFile(Queue *q, FILE *f);
void displayRestockQueue(Queue *q);

#endif