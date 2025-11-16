#ifndef SALES_H
#define SALES_H

#include <stdio.h>

typedef struct Sale {
    int id;
    int product_id;
    int qty;
    double total;
    int date;
    char customer[64];
    struct Sale *next;
} Sale;

typedef struct {
    Sale *head;
    int next_id;
} SalesList;

void initSalesList(SalesList *s);
void freeSalesList(SalesList *s);
void addSale(SalesList *s, Sale sale);
void displaySalesHistory(SalesList *s);
int saveSalesToFile(SalesList *s, FILE *f);
int loadSalesFromFile(SalesList *s, FILE *f);

#endif