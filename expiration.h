#ifndef EXPIRATION_H
#define EXPIRATION_H

#include <stdio.h>

typedef struct {
    int product_id;
    int expiry; // YYYYMMDD
} ExpItem;

typedef struct {
    ExpItem *items;
    int size;
    int capacity;
} MinHeap;

void initMinHeap(MinHeap *h);
void freeMinHeap(MinHeap *h);
void insertMinHeap(MinHeap *h, ExpItem it);
ExpItem extractMin(MinHeap *h);
int peekMinExpiry(MinHeap *h);
int saveExpirationToFile(MinHeap *h, FILE *f);
int loadExpirationFromFile(MinHeap *h, FILE *f);
void viewExpiring(MinHeap *h);

#endif