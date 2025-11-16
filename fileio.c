#include "fileio.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

static FILE* openFile(const char *path, const char *mode) {
    // try to create directory "data" if needed
    struct stat st = {0};
    if (stat("data", &st) == -1) {
#ifdef _WIN32
        mkdir("data");
#else
        mkdir("data", 0700);
#endif
    }
    FILE *f = fopen(path, mode);
    if (!f) {
        // silent fail (file may not exist for read)
    }
    return f;
}

void loadAllData(ProductHashMap *productDB, MinHeap *expHeap,
                 PriorityQueue *orderPQ, Queue *restockQ, SalesList *salesList,
                 AuthMap *auth) {
    FILE *f;

    f = openFile(PRODUCT_FILE, "rb");
    if (f) { loadProductsFromFile(productDB, f); fclose(f); } else initProductDB(productDB);

    f = openFile(EXPIRATION_FILE, "rb");
    if (f) { loadExpirationFromFile(expHeap, f); fclose(f); } else initMinHeap(expHeap);

    f = openFile(ORDER_FILE, "rb");
    if (f) { loadOrdersFromFile(orderPQ, f); fclose(f); } else initPriorityQueue(orderPQ);

    f = openFile(RESTOCK_FILE, "rb");
    if (f) { loadRestockFromFile(restockQ, f); fclose(f); } else initQueue(restockQ);

    f = openFile(SALES_FILE, "rb");
    if (f) { loadSalesFromFile(salesList, f); fclose(f); } else initSalesList(salesList);

    f = openFile(LOGIN_FILE, "rb");
    if (f) { loadAuthFromFile(auth, f); fclose(f); }
    else {
        initAuthMap(auth);
        // Default admin
        registerUser(auth, "admin", "admin", ROLE_ADMIN);
        registerUser(auth, "guest", "guest", ROLE_CUSTOMER);
        printf("No login file found. Created default users.\n");
    }
    printf("Data loaded.\n");
}

void saveAllData(ProductHashMap *productDB, MinHeap *expHeap,
                 PriorityQueue *orderPQ, Queue *restockQ, SalesList *salesList,
                 AuthMap *auth) {
    FILE *f;
    f = openFile(PRODUCT_FILE, "wb");
    if (f) { saveProductsToFile(productDB, f); fclose(f); }

    f = openFile(EXPIRATION_FILE, "wb");
    if (f) { saveExpirationToFile(expHeap, f); fclose(f); }

    f = openFile(ORDER_FILE, "wb");
    if (f) { saveOrdersToFile(orderPQ, f); fclose(f); }

    f = openFile(RESTOCK_FILE, "wb");
    if (f) { saveRestockToFile(restockQ, f); fclose(f); }

    f = openFile(SALES_FILE, "wb");
    if (f) { saveSalesToFile(salesList, f); fclose(f); }

    f = openFile(LOGIN_FILE, "wb");
    if (f) { saveAuthToFile(auth, f); fclose(f); }

    printf("All data saved.\n");
}