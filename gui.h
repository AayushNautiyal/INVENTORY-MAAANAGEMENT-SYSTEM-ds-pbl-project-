#ifndef GUI_H
#define GUI_H

#include <gtk/gtk.h>
#include "product.h"
#include "expiration.h"
#include "order.h"
#include "restock.h"
#include "sales.h"
#include "auth.h"

// Application data structure
typedef struct {
    ProductHashMap *productDB;
    MinHeap *expHeap;
    PriorityQueue *orderPQ;
    Queue *restockQ;
    SalesList *salesList;
    AuthMap *auth;
    Role currentRole;
    char currentUsername[64];
    GtkWidget *mainWindow;
    GtkWidget *mainBox;
} AppData;

// Function declarations
void show_login_screen(AppData *app);
void show_admin_menu(AppData *app);
void show_customer_menu(AppData *app);
void show_message_dialog(GtkWindow *parent, const char *title, const char *message, GtkMessageType type);

#endif // GUI_H