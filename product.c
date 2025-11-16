#include "product.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static unsigned long hash_int(int x) {
    return (unsigned long)x;
}

void initProductDB(ProductHashMap *db) {
    for (int i=0;i<PRODUCT_TABLE_SIZE;i++) db->buckets[i] = NULL;
    db->next_id = 1;
}

void freeProductDB(ProductHashMap *db) {
    for (int i=0;i<PRODUCT_TABLE_SIZE;i++) {
        Product *p = db->buckets[i];
        while (p) { Product *t = p; p = p->next; free(t); }
        db->buckets[i] = NULL;
    }
}

Product* findProduct(ProductHashMap *db, int id) {
    unsigned long h = hash_int(id) % PRODUCT_TABLE_SIZE;
    Product *p = db->buckets[h];
    while (p) { if (p->id == id) return p; p = p->next; }
    return NULL;
}

Product* findProductByName(ProductHashMap *db, const char *name) {
    for (int i=0;i<PRODUCT_TABLE_SIZE;i++) {
        Product *p = db->buckets[i];
        while (p) { if (strcmp(p->name, name) == 0) return p; p = p->next; }
    }
    return NULL;
}

Product* insertProduct(ProductHashMap *db, Product p) {
    Product *node = (Product*)malloc(sizeof(Product));
    *node = p;
    if (node->id == 0) node->id = db->next_id++;
    unsigned long h = hash_int(node->id) % PRODUCT_TABLE_SIZE;
    node->next = db->buckets[h];
    db->buckets[h] = node;
    return node;
}

int deleteProduct(ProductHashMap *db, int id) {
    unsigned long h = hash_int(id) % PRODUCT_TABLE_SIZE;
    Product *p = db->buckets[h], *prev=NULL;
    while (p) {
        if (p->id == id) {
            if (prev) prev->next = p->next; else db->buckets[h] = p->next;
            free(p);
            return 1;
        }
        prev = p; p = p->next;
    }
    return 0;
}

void displayAllProducts(ProductHashMap *db) {
    printf("\nID   Name                          Qty   Price    Expiry\n");
    printf("---------------------------------------------------------\n");
    for (int i=0;i<PRODUCT_TABLE_SIZE;i++) {
        Product *p = db->buckets[i];
        while (p) {
            printf("%-4d %-30s %-5d %-8.2f %d\n", p->id, p->name, p->qty, p->price, p->expiry);
            p = p->next;
        }
    }
}

int saveProductsToFile(ProductHashMap *db, FILE *f) {
    if (!f) return 0;
    unsigned int count = 0;
    for (int i=0;i<PRODUCT_TABLE_SIZE;i++) {
        Product *p = db->buckets[i];
        while (p) { count++; p = p->next; }
    }
    if (fwrite(&count, sizeof(count), 1, f) != 1) return 0;
    if (fwrite(&db->next_id, sizeof(db->next_id), 1, f) != 1) return 0;
    for (int i=0;i<PRODUCT_TABLE_SIZE;i++) {
        Product *p = db->buckets[i];
        while (p) {
            Product tmp = *p;
            tmp.next = NULL;
            if (fwrite(&tmp, sizeof(Product), 1, f) != 1) return 0;
            p = p->next;
        }
    }
    return 1;
}

int loadProductsFromFile(ProductHashMap *db, FILE *f) {
    if (!f) return 0;
    initProductDB(db);
    unsigned int count = 0;
    if (fread(&count, sizeof(count), 1, f) != 1) return 0;
    if (fread(&db->next_id, sizeof(db->next_id), 1, f) != 1) return 0;
    for (unsigned int i=0;i<count;i++) {
        Product tmp;
        if (fread(&tmp, sizeof(Product), 1, f) != 1) return 0;
        tmp.next = NULL;
        insertProduct(db, tmp);
    }
    return 1;
}