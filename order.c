#include "order.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static void swap(Order *a, Order *b) { Order t=*a; *a=*b; *b=t; }

void initPriorityQueue(PriorityQueue *q) {
    q->capacity = 16;
    q->size = 0;
    q->items = (Order*)malloc(sizeof(Order)*q->capacity);
    q->next_id = 1;
}

void freePriorityQueue(PriorityQueue *q) {
    if (q->items) free(q->items);
    q->items = NULL; q->size = 0; q->capacity = 0;
}

static void heapify_up(PriorityQueue *q, int idx) {
    while (idx > 0) {
        int parent = (idx-1)/2;
        if (q->items[parent].priority <= q->items[idx].priority) break;
        swap(&q->items[parent], &q->items[idx]);
        idx = parent;
    }
}

static void heapify_down(PriorityQueue *q, int idx) {
    while (1) {
        int l = idx*2+1, r = idx*2+2, smallest = idx;
        if (l < q->size && q->items[l].priority < q->items[smallest].priority) smallest = l;
        if (r < q->size && q->items[r].priority < q->items[smallest].priority) smallest = r;
        if (smallest == idx) break;
        swap(&q->items[smallest], &q->items[idx]);
        idx = smallest;
    }
}

void enqueueOrder(PriorityQueue *q, Order o) {
    if (q->size >= q->capacity) {
        q->capacity *= 2;
        q->items = (Order*)realloc(q->items, sizeof(Order)*q->capacity);
    }
    if (o.id == 0) o.id = q->next_id++;
    q->items[q->size] = o;
    heapify_up(q, q->size);
    q->size++;
}

Order dequeueOrder(PriorityQueue *q) {
    Order empty;
    memset(&empty, 0, sizeof(empty));
    if (q->size == 0) return empty;
    Order ret = q->items[0];
    q->size--;
    if (q->size > 0) {
        q->items[0] = q->items[q->size];
        heapify_down(q, 0);
    }
    return ret;
}

int saveOrdersToFile(PriorityQueue *q, FILE *f) {
    if (!f) return 0;
    unsigned int magic = 0x4F524431;
    if (fwrite(&magic, sizeof(magic), 1, f) != 1) return 0;
    if (fwrite(&q->size, sizeof(q->size), 1, f) != 1) return 0;
    if (fwrite(&q->next_id, sizeof(q->next_id), 1, f) != 1) return 0;
    if (q->size && fwrite(q->items, sizeof(Order), q->size, f) != (size_t)q->size) return 0;
    return 1;
}

int loadOrdersFromFile(PriorityQueue *q, FILE *f) {
    if (!f) return 0;
    initPriorityQueue(q);
    unsigned int magic = 0;
    long pos = ftell(f);
    if (fread(&magic, sizeof(magic), 1, f) != 1) return 0;
    if (magic == 0x4F524431) {
        if (fread(&q->size, sizeof(q->size), 1, f) != 1) return 0;
        if (fread(&q->next_id, sizeof(q->next_id), 1, f) != 1) return 0;
        if (q->size > 0) {
            q->capacity = q->size;
            q->items = (Order*)realloc(q->items, sizeof(Order)*q->capacity);
            if (fread(q->items, sizeof(Order), q->size, f) != (size_t)q->size) return 0;
        }
        return 1;
    } else {
        fseek(f, pos, SEEK_SET);
        if (fread(&q->size, sizeof(q->size), 1, f) != 1) return 0;
        if (fread(&q->next_id, sizeof(q->next_id), 1, f) != 1) return 0;
        if (q->size > 0) {
            q->capacity = q->size;
            q->items = (Order*)realloc(q->items, sizeof(Order)*q->capacity);
            size_t legacy_item_size = sizeof(int)*4; /* id, product_id, qty, priority */
            for (int i=0;i<q->size;i++) {
                unsigned char buf[256];
                if (fread(buf, legacy_item_size, 1, f) != 1) return 0;
                Order o; memset(&o, 0, sizeof(o));
                int *ip = (int*)buf;
                o.id = ip[0]; o.product_id = ip[1]; o.qty = ip[2]; o.priority = ip[3];
                strncpy(o.customer, "", sizeof(o.customer));
                q->items[i] = o;
            }
        }
        return 1;
    }
}

void displayOrders(PriorityQueue *q) {
    printf("\nPending Orders:\n");
    for (int i=0;i<q->size;i++) {
        printf("OrderID:%d Prod:%d Qty:%d Pri:%d\n", q->items[i].id, q->items[i].product_id, q->items[i].qty, q->items[i].priority);
    }
}