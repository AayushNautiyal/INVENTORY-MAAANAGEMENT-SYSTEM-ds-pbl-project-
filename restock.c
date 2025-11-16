#include "restock.h"
#include <stdlib.h>
#include <stdio.h>

void initQueue(Queue *q) {
    q->capacity = 16;
    q->items = (RestockRequest*)malloc(sizeof(RestockRequest)*q->capacity);
    q->head = q->tail = q->size = 0;
}

void freeQueue(Queue *q) {
    if (q->items) free(q->items);
    q->items = NULL; q->capacity = q->head = q->tail = q->size = 0;
}

void enqueueRestock(Queue *q, RestockRequest r) {
    if (q->size >= q->capacity) {
        int newcap = q->capacity*2;
        RestockRequest *newitems = (RestockRequest*)malloc(sizeof(RestockRequest)*newcap);
        for (int i=0;i<q->size;i++) newitems[i] = q->items[(q->head + i) % q->capacity];
        free(q->items);
        q->items = newitems;
        q->capacity = newcap;
        q->head = 0; q->tail = q->size;
    }
    q->items[q->tail] = r;
    q->tail = (q->tail + 1) % q->capacity;
    q->size++;
}

RestockRequest dequeueRestock(Queue *q) {
    RestockRequest empty = {0,0};
    if (q->size == 0) return empty;
    RestockRequest r = q->items[q->head];
    q->head = (q->head + 1) % q->capacity;
    q->size--;
    return r;
}

int saveRestockToFile(Queue *q, FILE *f) {
    if (!f) return 0;
    if (fwrite(&q->size, sizeof(q->size), 1, f) != 1) return 0;
    for (int i=0;i<q->size;i++) {
        RestockRequest r = q->items[(q->head + i) % q->capacity];
        if (fwrite(&r, sizeof(r), 1, f) != 1) return 0;
    }
    return 1;
}

int loadRestockFromFile(Queue *q, FILE *f) {
    if (!f) return 0;
    initQueue(q);
    if (fread(&q->size, sizeof(q->size), 1, f) != 1) return 0;
    for (int i=0;i<q->size;i++) {
        RestockRequest r;
        if (fread(&r, sizeof(r), 1, f) != 1) return 0;
        enqueueRestock(q, r);
    }
    return 1;
}

void displayRestockQueue(Queue *q) {
    printf("\nRestock Requests:\n");
    for (int i=0;i<q->size;i++) {
        RestockRequest r = q->items[(q->head + i) % q->capacity];
        printf("Product %d Qty %d\n", r.product_id, r.qty);
    }
}