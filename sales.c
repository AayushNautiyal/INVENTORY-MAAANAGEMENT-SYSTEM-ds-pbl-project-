#include "sales.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

void initSalesList(SalesList *s) {
    s->head = NULL;
    s->next_id = 1;
}

void freeSalesList(SalesList *s) {
    Sale *p = s->head;
    while (p) { Sale *t = p; p = p->next; free(t); }
    s->head = NULL;
}

void addSale(SalesList *s, Sale sale) {
    Sale *n = (Sale*)malloc(sizeof(Sale));
    *n = sale;
    if (n->id == 0) n->id = s->next_id++;
    n->next = s->head;
    s->head = n;
}

void displaySalesHistory(SalesList *s) {
    printf("\nSales History:\nID ProdID Qty Total Date Customer\n-----------------------------------\n");
    Sale *p = s->head;
    while (p) {
        printf("%d   %d      %d   %.2f  %d  %s\n", p->id, p->product_id, p->qty, p->total, p->date, p->customer);
        p = p->next;
    }
}

int saveSalesToFile(SalesList *s, FILE *f) {
    if (!f) return 0;
    unsigned int magic = 0x53414C31;
    if (fwrite(&magic, sizeof(magic), 1, f) != 1) return 0;
    unsigned int count = 0;
    Sale *p = s->head;
    while (p) { count++; p = p->next; }
    if (fwrite(&count, sizeof(count), 1, f) != 1) return 0;
    if (fwrite(&s->next_id, sizeof(s->next_id), 1, f) != 1) return 0;
    p = s->head;
    while (p) {
        Sale tmp = *p;
        tmp.next = NULL;
        if (fwrite(&tmp, sizeof(Sale), 1, f) != 1) return 0;
        p = p->next;
    }
    return 1;
}

int loadSalesFromFile(SalesList *s, FILE *f) {
    if (!f) return 0;
    initSalesList(s);
    unsigned int magic = 0;
    long pos = ftell(f);
    if (fread(&magic, sizeof(magic), 1, f) != 1) return 0;
    if (magic == 0x53414C31) {
        unsigned int count = 0;
        if (fread(&count, sizeof(count), 1, f) != 1) return 0;
        if (fread(&s->next_id, sizeof(s->next_id), 1, f) != 1) return 0;
        for (unsigned int i=0;i<count;i++) {
            Sale tmp;
            if (fread(&tmp, sizeof(Sale), 1, f) != 1) return 0;
            tmp.next = NULL;
            addSale(s, tmp);
        }
        return 1;
    } else {
        fseek(f, pos, SEEK_SET);
        unsigned int count = 0;
        if (fread(&count, sizeof(count), 1, f) != 1) return 0;
        if (fread(&s->next_id, sizeof(s->next_id), 1, f) != 1) return 0;
        typedef struct { int id; int product_id; int qty; double total; int date; void* next; } LegacySale;
        for (unsigned int i=0;i<count;i++) {
            LegacySale ls;
            if (fread(&ls, sizeof(LegacySale), 1, f) != 1) return 0;
            Sale tmp;
            memset(&tmp, 0, sizeof(tmp));
            tmp.id = ls.id; tmp.product_id = ls.product_id; tmp.qty = ls.qty; tmp.total = ls.total; tmp.date = ls.date;
            tmp.next = NULL;
            addSale(s, tmp);
        }
        return 1;
    }
}