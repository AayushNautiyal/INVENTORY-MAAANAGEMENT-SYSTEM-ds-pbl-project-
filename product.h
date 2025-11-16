#ifndef PRODUCT_H
#define PRODUCT_H

#include <stdio.h>

#define PRODUCT_TABLE_SIZE 1021

typedef struct Product {
    int id;
    char name[64];
    int qty;
    double price;
    int expiry; // YYYYMMDD (0 if no expiry)
    struct Product *next;
} Product;

typedef struct {
    Product *buckets[PRODUCT_TABLE_SIZE];
    int next_id;
} ProductHashMap;

void initProductDB(ProductHashMap *db);
void freeProductDB(ProductHashMap *db);
Product* findProduct(ProductHashMap *db, int id);
Product* findProductByName(ProductHashMap *db, const char *name);
Product* insertProduct(ProductHashMap *db, Product p);
int deleteProduct(ProductHashMap *db, int id);
void displayAllProducts(ProductHashMap *db);
int saveProductsToFile(ProductHashMap *db, FILE *f);
int loadProductsFromFile(ProductHashMap *db, FILE *f);

#endif