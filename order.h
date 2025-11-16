#ifndef ORDER_H
#define ORDER_H

#include <stdio.h>

typedef struct {
    int id;
    int product_id;
    int qty;
    int priority;
    char customer[64];
} Order;

typedef struct {
    Order *items;
    int size;
    int capacity;
    int next_id;
} PriorityQueue;

void initPriorityQueue(PriorityQueue *q);
void freePriorityQueue(PriorityQueue *q);
void enqueueOrder(PriorityQueue *q, Order o);
Order dequeueOrder(PriorityQueue *q);
int saveOrdersToFile(PriorityQueue *q, FILE *f);
int loadOrdersFromFile(PriorityQueue *q, FILE *f);
void displayOrders(PriorityQueue *q);

#endif