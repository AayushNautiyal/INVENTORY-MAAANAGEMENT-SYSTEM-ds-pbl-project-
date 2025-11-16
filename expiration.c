#include "expiration.h"
#include <stdlib.h>
#include <stdio.h>

static void heap_swap(ExpItem *a, ExpItem *b) { ExpItem t=*a; *a=*b; *b=t; }

void initMinHeap(MinHeap *h) {
    h->capacity = 16;
    h->size = 0;
    h->items = (ExpItem*)malloc(sizeof(ExpItem)*h->capacity);
}

void freeMinHeap(MinHeap *h) {
    if (h->items) free(h->items);
    h->items = NULL; h->size = 0; h->capacity = 0;
}

static void heapify_up(MinHeap *h, int idx) {
    while (idx > 0) {
        int parent = (idx-1)/2;
        if (h->items[parent].expiry <= h->items[idx].expiry) break;
        heap_swap(&h->items[parent], &h->items[idx]);
        idx = parent;
    }
}

static void heapify_down(MinHeap *h, int idx) {
    while (1) {
        int l = idx*2+1, r = idx*2+2, smallest = idx;
        if (l < h->size && h->items[l].expiry < h->items[smallest].expiry) smallest = l;
        if (r < h->size && h->items[r].expiry < h->items[smallest].expiry) smallest = r;
        if (smallest == idx) break;
        heap_swap(&h->items[smallest], &h->items[idx]);
        idx = smallest;
    }
}

void insertMinHeap(MinHeap *h, ExpItem it) {
    if (h->size >= h->capacity) {
        h->capacity *= 2;
        h->items = (ExpItem*)realloc(h->items, sizeof(ExpItem)*h->capacity);
    }
    h->items[h->size] = it;
    heapify_up(h, h->size);
    h->size++;
}

ExpItem extractMin(MinHeap *h) {
    ExpItem ret = {0,0};
    if (h->size == 0) return ret;
    ret = h->items[0];
    h->size--;
    if (h->size > 0) {
        h->items[0] = h->items[h->size];
        heapify_down(h, 0);
    }
    return ret;
}

int peekMinExpiry(MinHeap *h) {
    if (h->size == 0) return 0;
    return h->items[0].expiry;
}

int saveExpirationToFile(MinHeap *h, FILE *f) {
    if (!f) return 0;
    if (fwrite(&h->size, sizeof(h->size), 1, f) != 1) return 0;
    if (h->size && fwrite(h->items, sizeof(ExpItem), h->size, f) != (size_t)h->size) return 0;
    return 1;
}

int loadExpirationFromFile(MinHeap *h, FILE *f) {
    if (!f) return 0;
    initMinHeap(h);
    if (fread(&h->size, sizeof(h->size), 1, f) != 1) return 0;
    if (h->size > 0) {
        h->capacity = h->size;
        h->items = (ExpItem*)realloc(h->items, sizeof(ExpItem)*h->capacity);
        if (fread(h->items, sizeof(ExpItem), h->size, f) != (size_t)h->size) return 0;
    }
    return 1;
}

void viewExpiring(MinHeap *h) {
    printf("\nExpiring items (soonest first):\n");
    for (int i=0;i<h->size;i++) {
        printf("Product ID: %d  Expiry: %d\n", h->items[i].product_id, h->items[i].expiry);
    }
}