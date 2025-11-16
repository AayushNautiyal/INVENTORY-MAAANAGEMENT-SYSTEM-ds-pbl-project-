#ifndef FILEIO_H
#define FILEIO_H

#include "product.h"
#include "expiration.h"
#include "order.h"
#include "restock.h"
#include "sales.h"
#include "auth.h"

#define PRODUCT_FILE "data/products.dat"
#define EXPIRATION_FILE "data/expiration.dat"
#define ORDER_FILE "data/orders.dat"
#define RESTOCK_FILE "data/restock.dat"
#define SALES_FILE "data/sales.dat"
#define LOGIN_FILE "data/login.dat"

void loadAllData(ProductHashMap *productDB, MinHeap *expHeap,
                 PriorityQueue *orderPQ, Queue *restockQ, SalesList *salesList,
                 AuthMap *auth);
void saveAllData(ProductHashMap *productDB, MinHeap *expHeap,
                 PriorityQueue *orderPQ, Queue *restockQ, SalesList *salesList,
                 AuthMap *auth);

#endif