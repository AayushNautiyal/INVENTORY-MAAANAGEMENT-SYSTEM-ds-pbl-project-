#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "product.h"
#include "expiration.h"
#include "order.h"
#include "restock.h"
#include "sales.h"
#include "fileio.h"
#include "auth.h"

// Global data structures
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

// Forward declarations
void show_login_screen(AppData *app);
void show_main_menu(AppData *app);
void show_admin_menu(AppData *app);
void show_customer_menu(AppData *app);
void on_add_restock_clicked(GtkWidget *widget, gpointer data);
void on_process_restock_clicked(GtkWidget *widget, gpointer data);
static void refresh_restock_buffer(GtkTextBuffer *buffer, Queue *q);

// Utility function to show message dialog
void show_message_dialog(GtkWindow *parent, const char *title, const char *message, GtkMessageType type) {
    (void)type;
    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), title);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), parent);
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_start(content, 12);
    gtk_widget_set_margin_end(content, 12);
    gtk_widget_set_margin_top(content, 12);
    gtk_widget_set_margin_bottom(content, 12);
    gtk_window_set_child(GTK_WINDOW(dialog), content);

    GtkWidget *label = gtk_label_new(message);
    gtk_label_set_wrap(GTK_LABEL(label), TRUE);
    gtk_box_append(GTK_BOX(content), label);

    GtkWidget *ok = gtk_button_new_with_label("OK");
    gtk_widget_add_css_class(ok, "suggested-action");
    gtk_box_append(GTK_BOX(content), ok);
    g_signal_connect_swapped(ok, "clicked", G_CALLBACK(gtk_window_destroy), dialog);

    gtk_window_present(GTK_WINDOW(dialog));
}

// Login callbacks
void on_login_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    
    GtkWidget *username_entry = g_object_get_data(G_OBJECT(widget), "username");
    GtkWidget *password_entry = g_object_get_data(G_OBJECT(widget), "password");
    
    GtkEntryBuffer *username_buf = gtk_entry_get_buffer(GTK_ENTRY(username_entry));
    GtkEntryBuffer *password_buf = gtk_entry_get_buffer(GTK_ENTRY(password_entry));
    
    const char *username = gtk_entry_buffer_get_text(username_buf);
    const char *password = gtk_entry_buffer_get_text(password_buf);
    
    Role role;
    if (loginUser(app->auth, username, password, &role)) {
        strncpy(app->currentUsername, username, sizeof(app->currentUsername) - 1);
        app->currentRole = role;
        
        if (role == ROLE_ADMIN) {
            show_admin_menu(app);
        } else {
            show_customer_menu(app);
        }
    } else {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Login Failed", 
                          "Invalid username or password", GTK_MESSAGE_ERROR);
    }
}

void on_register_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    
    GtkWidget *username_entry = g_object_get_data(G_OBJECT(widget), "username");
    GtkWidget *password_entry = g_object_get_data(G_OBJECT(widget), "password");
    
    GtkEntryBuffer *username_buf = gtk_entry_get_buffer(GTK_ENTRY(username_entry));
    GtkEntryBuffer *password_buf = gtk_entry_get_buffer(GTK_ENTRY(password_entry));
    
    const char *username = gtk_entry_buffer_get_text(username_buf);
    const char *password = gtk_entry_buffer_get_text(password_buf);
    
    if (strlen(username) == 0 || strlen(password) == 0) {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Error", 
                          "Username and password cannot be empty", GTK_MESSAGE_ERROR);
        return;
    }
    
    if (registerUser(app->auth, username, password, ROLE_CUSTOMER)) {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Success", 
                          "Registration successful! Please login.", GTK_MESSAGE_INFO);
        gtk_entry_buffer_set_text(password_buf, "", 0);
    } else {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Error", 
                          "Username already exists", GTK_MESSAGE_ERROR);
    }
}

// Product display callbacks
void refresh_product_list(GtkWidget *column_view, ProductHashMap *db) {
    GtkSingleSelection *selection = GTK_SINGLE_SELECTION(gtk_column_view_get_model(GTK_COLUMN_VIEW(column_view)));
    GListStore *store = G_LIST_STORE(gtk_single_selection_get_model(selection));
    
    g_list_store_remove_all(store);
    
    // We'll need to create a simple string list for GTK4
    // For simplicity, we'll use a text view instead
}

void on_add_product_response(GtkWidget *button, gpointer data) {
    AppData *app = (AppData*)data;
    GtkWidget *dialog = g_object_get_data(G_OBJECT(button), "dialog");
    GtkWidget *name_entry = g_object_get_data(G_OBJECT(button), "name");
    GtkWidget *qty_spin = g_object_get_data(G_OBJECT(button), "qty");
    GtkWidget *price_spin = g_object_get_data(G_OBJECT(button), "price");
    GtkWidget *expiry_spin = g_object_get_data(G_OBJECT(button), "expiry");
    
    Product p = (Product){0};
    GtkEntryBuffer *buf = gtk_entry_get_buffer(GTK_ENTRY(name_entry));
    const char *name = gtk_entry_buffer_get_text(buf);
    if (!name || strlen(name) == 0) {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Error", "Product name cannot be empty", GTK_MESSAGE_ERROR);
    } else if (findProductByName(app->productDB, name)) {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Error", "Product with this name already exists", GTK_MESSAGE_ERROR);
    } else {
        strncpy(p.name, name, sizeof(p.name) - 1);
        p.qty = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(qty_spin));
        if (p.qty < 0) p.qty = 0;
        p.price = gtk_spin_button_get_value(GTK_SPIN_BUTTON(price_spin));
        if (p.price < 0) p.price = 0;
        p.expiry = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(expiry_spin));
        if (p.expiry < 0) p.expiry = 0;
        int valid = 1;
        if (p.expiry != 0) {
            int y = p.expiry / 10000;
            int m = (p.expiry / 100) % 100;
            int d = p.expiry % 100;
            if (y < 1900 || m < 1 || m > 12 || d < 1 || d > 31) valid = 0;
        }
        if (!valid) {
            show_message_dialog(GTK_WINDOW(app->mainWindow), "Error", "Invalid expiry date format", GTK_MESSAGE_ERROR);
        } else {
            insertProduct(app->productDB, p);
            if (p.expiry > 0) {
                ExpItem e = {.product_id = app->productDB->next_id - 1, .expiry = p.expiry};
                insertMinHeap(app->expHeap, e);
            }
            show_message_dialog(GTK_WINDOW(app->mainWindow), "Success", "Product added successfully", GTK_MESSAGE_INFO);
        }
    }
    if (dialog) gtk_window_destroy(GTK_WINDOW(dialog));
}

void on_add_product_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    
    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), "Add Product");
    gtk_window_set_default_size(GTK_WINDOW(dialog), 400, 300);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->mainWindow));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    
    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_start(content, 10);
    gtk_widget_set_margin_end(content, 10);
    gtk_widget_set_margin_top(content, 10);
    gtk_widget_set_margin_bottom(content, 10);
    gtk_window_set_child(GTK_WINDOW(dialog), content);
    
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_box_append(GTK_BOX(content), grid);
    
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Product Name:"), 0, 0, 1, 1);
    GtkWidget *name_entry = gtk_entry_new();
    gtk_grid_attach(GTK_GRID(grid), name_entry, 1, 0, 1, 1);
    
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Quantity:"), 0, 1, 1, 1);
    GtkWidget *qty_spin = gtk_spin_button_new_with_range(0, 10000, 1);
    gtk_grid_attach(GTK_GRID(grid), qty_spin, 1, 1, 1, 1);
    
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Price:"), 0, 2, 1, 1);
    GtkWidget *price_spin = gtk_spin_button_new_with_range(0, 100000, 0.01);
    gtk_spin_button_set_digits(GTK_SPIN_BUTTON(price_spin), 2);
    gtk_grid_attach(GTK_GRID(grid), price_spin, 1, 2, 1, 1);
    
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Expiry (YYYYMMDD):"), 0, 3, 1, 1);
    GtkWidget *expiry_spin = gtk_spin_button_new_with_range(0, 99991231, 1);
    gtk_grid_attach(GTK_GRID(grid), expiry_spin, 1, 3, 1, 1);
    
    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_append(GTK_BOX(content), buttons);
    GtkWidget *add_btn = gtk_button_new_with_label("Add");
    GtkWidget *cancel_btn = gtk_button_new_with_label("Cancel");
    gtk_widget_add_css_class(add_btn, "suggested-action");
    gtk_widget_add_css_class(cancel_btn, "suggested-action");
    gtk_box_append(GTK_BOX(buttons), add_btn);
    gtk_box_append(GTK_BOX(buttons), cancel_btn);
    
    g_object_set_data(G_OBJECT(add_btn), "dialog", dialog);
    g_object_set_data(G_OBJECT(add_btn), "name", name_entry);
    g_object_set_data(G_OBJECT(add_btn), "qty", qty_spin);
    g_object_set_data(G_OBJECT(add_btn), "price", price_spin);
    g_object_set_data(G_OBJECT(add_btn), "expiry", expiry_spin);
    g_signal_connect(add_btn, "clicked", G_CALLBACK(on_add_product_response), app);
    g_signal_connect_swapped(cancel_btn, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    
    gtk_window_present(GTK_WINDOW(dialog));
}

void on_view_products_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    
    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), "View Products");
    gtk_window_set_default_size(GTK_WINDOW(dialog), 700, 400);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->mainWindow));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_window_set_child(GTK_WINDOW(dialog), box);
    
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_box_append(GTK_BOX(box), scrolled);
    
    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "boxed-list");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);
    
    GtkWidget *header = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(header), 12);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("ID"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Name"), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Qty"), 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Price"), 3, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Expiry"), 4, 0, 1, 1);
    gtk_list_box_append(GTK_LIST_BOX(list), header);
    
    for (int i = 0; i < PRODUCT_TABLE_SIZE; i++) {
        Product *p = app->productDB->buckets[i];
        while (p) {
            GtkWidget *row = gtk_grid_new();
            gtk_grid_set_column_spacing(GTK_GRID(row), 12);
            char id[16], qty[16], price[32], expiry[16];
            snprintf(id, sizeof(id), "%d", p->id);
            snprintf(qty, sizeof(qty), "%d", p->qty);
            snprintf(price, sizeof(price), "$%.2f", p->price);
            snprintf(expiry, sizeof(expiry), "%d", p->expiry);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(id), 0, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(p->name), 1, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(qty), 2, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(price), 3, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(expiry), 4, 0, 1, 1);
            gtk_list_box_append(GTK_LIST_BOX(list), row);
            p = p->next;
        }
    }
    
    GtkWidget *close_btn = gtk_button_new_with_label("Close");
    gtk_widget_add_css_class(close_btn, "suggested-action");
    gtk_box_append(GTK_BOX(box), close_btn);
    g_signal_connect_swapped(close_btn, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    
    gtk_window_present(GTK_WINDOW(dialog));
}

void on_view_expiries_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    
    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), "Expiring Products");
    gtk_window_set_default_size(GTK_WINDOW(dialog), 600, 400);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->mainWindow));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_window_set_child(GTK_WINDOW(dialog), box);
    
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_box_append(GTK_BOX(box), scrolled);
    
    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "boxed-list");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);
    
    GtkWidget *header = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(header), 12);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Product ID"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Name"), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Expiry"), 2, 0, 1, 1);
    gtk_list_box_append(GTK_LIST_BOX(list), header);
    
    MinHeap temp = {.items = NULL, .size = app->expHeap->size, .capacity = app->expHeap->size};
    if (temp.size > 0) {
        temp.items = (ExpItem*)malloc(sizeof(ExpItem) * temp.capacity);
        memcpy(temp.items, app->expHeap->items, sizeof(ExpItem) * temp.size);
    }
    while (temp.size > 0) {
        ExpItem it = extractMin(&temp);
        Product *p = findProduct(app->productDB, it.product_id);
        GtkWidget *row = gtk_grid_new();
        gtk_grid_set_column_spacing(GTK_GRID(row), 12);
        char pid[16], expiry[16];
        snprintf(pid, sizeof(pid), "%d", it.product_id);
        snprintf(expiry, sizeof(expiry), "%d", it.expiry);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(pid), 0, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(p ? p->name : "(deleted)"), 1, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(expiry), 2, 0, 1, 1);
        gtk_list_box_append(GTK_LIST_BOX(list), row);
    }
    if (temp.items) free(temp.items);
    
    GtkWidget *close_btn = gtk_button_new_with_label("Close");
    gtk_widget_add_css_class(close_btn, "suggested-action");
    gtk_box_append(GTK_BOX(box), close_btn);
    g_signal_connect_swapped(close_btn, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    
    gtk_window_present(GTK_WINDOW(dialog));
}

void on_place_order_response(GtkWidget *button, gpointer data) {
    AppData *app = (AppData*)data;
    GtkWidget *dialog = g_object_get_data(G_OBJECT(button), "dialog");
    GtkWidget *pid_spin = g_object_get_data(G_OBJECT(button), "pid");
    GtkWidget *qty_spin = g_object_get_data(G_OBJECT(button), "qty");
    GtkWidget *pri_spin = g_object_get_data(G_OBJECT(button), "pri");
    
    Order o = (Order){0};
    o.product_id = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(pid_spin));
    o.qty = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(qty_spin));
    o.priority = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(pri_spin));
    strncpy(o.customer, app->currentUsername, sizeof(o.customer)-1);
    
    Product *p = findProduct(app->productDB, o.product_id);
    if (!p) {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Error", "Product not found", GTK_MESSAGE_ERROR);
    } else if (p->qty < o.qty) {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Error", "Insufficient stock", GTK_MESSAGE_ERROR);
    } else {
        p->qty -= o.qty;
        enqueueOrder(app->orderPQ, o);
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Success", "Order placed successfully", GTK_MESSAGE_INFO);
    }
    if (dialog) gtk_window_destroy(GTK_WINDOW(dialog));
}

void on_place_order_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    
    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), "Place Order");
    gtk_window_set_default_size(GTK_WINDOW(dialog), 400, 250);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->mainWindow));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    
    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_start(content, 10);
    gtk_widget_set_margin_end(content, 10);
    gtk_widget_set_margin_top(content, 10);
    gtk_widget_set_margin_bottom(content, 10);
    gtk_window_set_child(GTK_WINDOW(dialog), content);
    
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_box_append(GTK_BOX(content), grid);
    
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Product ID:"), 0, 0, 1, 1);
    GtkWidget *pid_spin = gtk_spin_button_new_with_range(1, 10000, 1);
    gtk_grid_attach(GTK_GRID(grid), pid_spin, 1, 0, 1, 1);
    
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Quantity:"), 0, 1, 1, 1);
    GtkWidget *qty_spin = gtk_spin_button_new_with_range(1, 1000, 1);
    gtk_grid_attach(GTK_GRID(grid), qty_spin, 1, 1, 1, 1);
    
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Priority (lower=urgent):"), 0, 2, 1, 1);
    GtkWidget *pri_spin = gtk_spin_button_new_with_range(1, 10, 1);
    gtk_grid_attach(GTK_GRID(grid), pri_spin, 1, 2, 1, 1);
    
    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_append(GTK_BOX(content), buttons);
    GtkWidget *place_btn = gtk_button_new_with_label("Place Order");
    GtkWidget *cancel_btn = gtk_button_new_with_label("Cancel");
    gtk_widget_add_css_class(place_btn, "suggested-action");
    gtk_widget_add_css_class(cancel_btn, "suggested-action");
    gtk_box_append(GTK_BOX(buttons), place_btn);
    gtk_box_append(GTK_BOX(buttons), cancel_btn);
    
    g_object_set_data(G_OBJECT(place_btn), "dialog", dialog);
    g_object_set_data(G_OBJECT(place_btn), "pid", pid_spin);
    g_object_set_data(G_OBJECT(place_btn), "qty", qty_spin);
    g_object_set_data(G_OBJECT(place_btn), "pri", pri_spin);
    g_signal_connect(place_btn, "clicked", G_CALLBACK(on_place_order_response), app);
    g_signal_connect_swapped(cancel_btn, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    
    gtk_window_present(GTK_WINDOW(dialog));
}

void on_process_order_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    
    Order o = dequeueOrder(app->orderPQ);
    if (o.id == 0) {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Info", "No pending orders", GTK_MESSAGE_INFO);
        return;
    }
    
    Product *p = findProduct(app->productDB, o.product_id);
    double total = 0.0;
    if (p) total = o.qty * p->price;
    
    Sale s = {.id = 0, .product_id = o.product_id, .qty = o.qty, .total = total, .date = 0};
    strncpy(s.customer, o.customer, sizeof(s.customer)-1);
    addSale(app->salesList, s);
    
    char msg[256];
    snprintf(msg, sizeof(msg), "Processed order %d\nTotal: $%.2f", o.id, total);
    show_message_dialog(GTK_WINDOW(app->mainWindow), "Success", msg, GTK_MESSAGE_INFO);
}

void on_view_orders_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    
    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), "Pending Orders");
    gtk_window_set_default_size(GTK_WINDOW(dialog), 500, 300);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->mainWindow));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_window_set_child(GTK_WINDOW(dialog), box);
    
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_box_append(GTK_BOX(box), scrolled);
    
    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "boxed-list");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);
    
    GtkWidget *header = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(header), 12);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Order ID"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Product ID"), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Quantity"), 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Priority"), 3, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Customer"), 4, 0, 1, 1);
    gtk_list_box_append(GTK_LIST_BOX(list), header);
    
    PriorityQueue tmp = {.items = NULL, .size = app->orderPQ->size, .capacity = app->orderPQ->size, .next_id = app->orderPQ->next_id};
    if (tmp.size > 0) {
        tmp.items = (Order*)malloc(sizeof(Order) * tmp.capacity);
        memcpy(tmp.items, app->orderPQ->items, sizeof(Order) * tmp.size);
    }
    while (tmp.size > 0) {
        Order o = dequeueOrder(&tmp);
        GtkWidget *row = gtk_grid_new();
        gtk_grid_set_column_spacing(GTK_GRID(row), 12);
        char id[16], pid[16], qty[16], pri[16];
        snprintf(id, sizeof(id), "%d", o.id);
        snprintf(pid, sizeof(pid), "%d", o.product_id);
        snprintf(qty, sizeof(qty), "%d", o.qty);
        snprintf(pri, sizeof(pri), "%d", o.priority);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(id), 0, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(pid), 1, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(qty), 2, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(pri), 3, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(o.customer), 4, 0, 1, 1);
        gtk_list_box_append(GTK_LIST_BOX(list), row);
    }
    if (tmp.items) free(tmp.items);
    
    GtkWidget *close_btn = gtk_button_new_with_label("Close");
    gtk_widget_add_css_class(close_btn, "suggested-action");
    gtk_box_append(GTK_BOX(box), close_btn);
    g_signal_connect_swapped(close_btn, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    
    gtk_window_present(GTK_WINDOW(dialog));
}

void on_view_sales_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    
    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), "Sales History");
    gtk_window_set_default_size(GTK_WINDOW(dialog), 700, 380);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->mainWindow));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_window_set_child(GTK_WINDOW(dialog), box);
    
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_box_append(GTK_BOX(box), scrolled);
    
    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "boxed-list");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);
    
    GtkWidget *header = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(header), 12);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Sale ID"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Product"), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Qty"), 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Total"), 3, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Date"), 4, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Customer"), 5, 0, 1, 1);
    gtk_list_box_append(GTK_LIST_BOX(list), header);
    
    Sale *s = app->salesList->head;
    while (s) {
        GtkWidget *row = gtk_grid_new();
        gtk_grid_set_column_spacing(GTK_GRID(row), 12);
        char sid[16], qty[16], total[32], date[16];
        Product *prod = findProduct(app->productDB, s->product_id);
        snprintf(sid, sizeof(sid), "%d", s->id);
        snprintf(qty, sizeof(qty), "%d", s->qty);
        snprintf(total, sizeof(total), "$%.2f", s->total);
        snprintf(date, sizeof(date), "%d", s->date);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(sid), 0, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(prod ? prod->name : "(deleted)"), 1, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(qty), 2, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(total), 3, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(date), 4, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new(s->customer), 5, 0, 1, 1);
        gtk_list_box_append(GTK_LIST_BOX(list), row);
        s = s->next;
    }
    
    GtkWidget *close_btn = gtk_button_new_with_label("Close");
    gtk_widget_add_css_class(close_btn, "suggested-action");
    gtk_box_append(GTK_BOX(box), close_btn);
    g_signal_connect_swapped(close_btn, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    
    gtk_window_present(GTK_WINDOW(dialog));
}

void on_handle_restock_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    
    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), "Restock Management");
    gtk_window_set_default_size(GTK_WINDOW(dialog), 400, 300);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->mainWindow));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_start(vbox, 10);
    gtk_widget_set_margin_end(vbox, 10);
    gtk_widget_set_margin_top(vbox, 10);
    gtk_widget_set_margin_bottom(vbox, 10);
    gtk_window_set_child(GTK_WINDOW(dialog), vbox);
    
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_box_append(GTK_BOX(vbox), scrolled);
    
    GtkWidget *text_view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(text_view), FALSE);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(text_view), TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), text_view);
    
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view));
    char text[4096] = "Restock Queue:\n\n";
    for (int i = 0; i < app->restockQ->size; i++) {
        RestockRequest r = app->restockQ->items[(app->restockQ->head + i) % app->restockQ->capacity];
        char line[128];
        snprintf(line, sizeof(line), "Product ID: %d, Quantity: %d\n", r.product_id, r.qty);
        strcat(text, line);
    }
    gtk_text_buffer_set_text(buffer, text, -1);
    GtkWidget *controls = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(controls), 10);
    gtk_grid_set_column_spacing(GTK_GRID(controls), 10);
    gtk_widget_set_margin_start(controls, 10);
    gtk_widget_set_margin_end(controls, 10);
    gtk_widget_set_margin_top(controls, 10);
    gtk_widget_set_margin_bottom(controls, 10);
    gtk_box_append(GTK_BOX(vbox), controls);
    gtk_grid_attach(GTK_GRID(controls), gtk_label_new("Product ID:"), 0, 0, 1, 1);
    GtkWidget *pid_spin = gtk_spin_button_new_with_range(1, 10000, 1);
    gtk_grid_attach(GTK_GRID(controls), pid_spin, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(controls), gtk_label_new("Quantity:"), 0, 1, 1, 1);
    GtkWidget *qty_spin = gtk_spin_button_new_with_range(1, 100000, 1);
    gtk_grid_attach(GTK_GRID(controls), qty_spin, 1, 1, 1, 1);
    GtkWidget *btn_add = gtk_button_new_with_label("Add Request");
    GtkWidget *btn_proc = gtk_button_new_with_label("Process Next");
    gtk_widget_add_css_class(btn_add, "suggested-action");
    gtk_widget_add_css_class(btn_proc, "suggested-action");
    gtk_grid_attach(GTK_GRID(controls), btn_add, 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(controls), btn_proc, 1, 2, 1, 1);
    g_object_set_data(G_OBJECT(btn_add), "pid", pid_spin);
    g_object_set_data(G_OBJECT(btn_add), "qty", qty_spin);
    g_object_set_data(G_OBJECT(btn_add), "text_view", text_view);
    g_object_set_data(G_OBJECT(btn_proc), "text_view", text_view);
    g_signal_connect(btn_add, "clicked", G_CALLBACK(on_add_restock_clicked), app);
    g_signal_connect(btn_proc, "clicked", G_CALLBACK(on_process_restock_clicked), app);
    GtkWidget *close_btn = gtk_button_new_with_label("Close");
    gtk_widget_add_css_class(close_btn, "suggested-action");
    gtk_box_append(GTK_BOX(vbox), close_btn);
    g_signal_connect_swapped(close_btn, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    
    gtk_window_present(GTK_WINDOW(dialog));
}

static void refresh_restock_buffer(GtkTextBuffer *buffer, Queue *q) {
    char text[4096] = "Restock Queue:\n\n";
    for (int i = 0; i < q->size; i++) {
        RestockRequest r = q->items[(q->head + i) % q->capacity];
        char line[128];
        snprintf(line, sizeof(line), "Product ID: %d, Quantity: %d\n", r.product_id, r.qty);
        strcat(text, line);
    }
    gtk_text_buffer_set_text(buffer, text, -1);
}

void on_add_restock_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    GtkWidget *pid_spin = g_object_get_data(G_OBJECT(widget), "pid");
    GtkWidget *qty_spin = g_object_get_data(G_OBJECT(widget), "qty");
    GtkWidget *text_view = g_object_get_data(G_OBJECT(widget), "text_view");
    int pid = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(pid_spin));
    int qty = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(qty_spin));
    if (qty <= 0) {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Error", "Quantity must be greater than 0", GTK_MESSAGE_ERROR);
        return;
    }
    Product *p = findProduct(app->productDB, pid);
    if (!p) {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Error", "Product not found", GTK_MESSAGE_ERROR);
        return;
    }
    RestockRequest r = { .product_id = pid, .qty = qty };
    enqueueRestock(app->restockQ, r);
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view));
    refresh_restock_buffer(buffer, app->restockQ);
    show_message_dialog(GTK_WINDOW(app->mainWindow), "Success", "Restock request added", GTK_MESSAGE_INFO);
}

void on_process_restock_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    GtkWidget *text_view = g_object_get_data(G_OBJECT(widget), "text_view");
    RestockRequest r = dequeueRestock(app->restockQ);
    if (r.product_id == 0 && r.qty == 0) {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Info", "No restock requests", GTK_MESSAGE_INFO);
        return;
    }
    Product *p = findProduct(app->productDB, r.product_id);
    if (!p) {
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Error", "Product not found. Request discarded.", GTK_MESSAGE_ERROR);
    } else {
        if (r.qty > 0) p->qty += r.qty;
        show_message_dialog(GTK_WINDOW(app->mainWindow), "Success", "Restock processed", GTK_MESSAGE_INFO);
    }
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view));
    refresh_restock_buffer(buffer, app->restockQ);
}

void on_logout_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    saveAllData(app->productDB, app->expHeap, app->orderPQ, app->restockQ, app->salesList, app->auth);
    show_login_screen(app);
}

void clear_window(AppData *app) {
    GtkWidget *child = gtk_window_get_child(GTK_WINDOW(app->mainWindow));
    if (child) {
        gtk_window_set_child(GTK_WINDOW(app->mainWindow), NULL);
    }
}

// Main menu screens
static void on_sales_search_by_name_go(GtkWidget *button, gpointer data) {
    AppData *app = (AppData*)data;
    GtkWidget *entry = g_object_get_data(G_OBJECT(button), "entry");
    GtkWidget *scrolled = g_object_get_data(G_OBJECT(button), "scrolled");
    GtkEntryBuffer *buf = gtk_entry_get_buffer(GTK_ENTRY(entry));
    const char *name = gtk_entry_buffer_get_text(buf);
    Product *prod = findProductByName(app->productDB, name);
    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "boxed-list");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);
    GtkWidget *header = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(header), 12);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Sale ID"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Customer"), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Qty"), 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Total"), 3, 0, 1, 1);
    gtk_list_box_append(GTK_LIST_BOX(list), header);
    if (prod) {
        Sale *p = app->salesList->head;
        while (p) {
            if (p->product_id == prod->id) {
                GtkWidget *row = gtk_grid_new();
                gtk_grid_set_column_spacing(GTK_GRID(row), 12);
                char sid[16], qty[16], total[32];
                snprintf(sid, sizeof(sid), "%d", p->id);
                snprintf(qty, sizeof(qty), "%d", p->qty);
                snprintf(total, sizeof(total), "$%.2f", p->total);
                gtk_grid_attach(GTK_GRID(row), gtk_label_new(sid), 0, 0, 1, 1);
                gtk_grid_attach(GTK_GRID(row), gtk_label_new(p->customer), 1, 0, 1, 1);
                gtk_grid_attach(GTK_GRID(row), gtk_label_new(qty), 2, 0, 1, 1);
                gtk_grid_attach(GTK_GRID(row), gtk_label_new(total), 3, 0, 1, 1);
                gtk_list_box_append(GTK_LIST_BOX(list), row);
            }
            p = p->next;
        }
    }
}

void on_sales_search_by_name_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), "Sales Search by Product Name");
    gtk_window_set_default_size(GTK_WINDOW(dialog), 600, 350);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->mainWindow));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_window_set_child(GTK_WINDOW(dialog), box);
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Enter product name");
    gtk_box_append(GTK_BOX(box), entry);
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_box_append(GTK_BOX(box), scrolled);
    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "boxed-list");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);
    GtkWidget *btn = gtk_button_new_with_label("Search");
    gtk_widget_add_css_class(btn, "suggested-action");
    gtk_box_append(GTK_BOX(box), btn);
    g_object_set_data(G_OBJECT(btn), "entry", entry);
    g_object_set_data(G_OBJECT(btn), "scrolled", scrolled);
    g_signal_connect(btn, "clicked", G_CALLBACK(on_sales_search_by_name_go), app);
    GtkWidget *close_btn = gtk_button_new_with_label("Close");
    gtk_widget_add_css_class(close_btn, "suggested-action");
    gtk_box_append(GTK_BOX(box), close_btn);
    g_signal_connect_swapped(close_btn, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    gtk_window_present(GTK_WINDOW(dialog));
}

static void on_sales_search_by_customer_go(GtkWidget *button, gpointer data) {
    AppData *app = (AppData*)data;
    GtkWidget *entry = g_object_get_data(G_OBJECT(button), "entry");
    GtkWidget *scrolled = g_object_get_data(G_OBJECT(button), "scrolled");
    GtkEntryBuffer *buf = gtk_entry_get_buffer(GTK_ENTRY(entry));
    const char *cust = gtk_entry_buffer_get_text(buf);
    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "boxed-list");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);
    GtkWidget *header = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(header), 12);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Sale ID"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Product"), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Qty"), 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Total"), 3, 0, 1, 1);
    gtk_list_box_append(GTK_LIST_BOX(list), header);
    Sale *p = app->salesList->head;
    while (p) {
        if (strcmp(p->customer, cust) == 0) {
            GtkWidget *row = gtk_grid_new();
            gtk_grid_set_column_spacing(GTK_GRID(row), 12);
            char sid[16], qty[16], total[32];
            Product *prod = findProduct(app->productDB, p->product_id);
            snprintf(sid, sizeof(sid), "%d", p->id);
            snprintf(qty, sizeof(qty), "%d", p->qty);
            snprintf(total, sizeof(total), "$%.2f", p->total);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(sid), 0, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(prod ? prod->name : "(deleted)"), 1, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(qty), 2, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(total), 3, 0, 1, 1);
            gtk_list_box_append(GTK_LIST_BOX(list), row);
        }
        p = p->next;
    }
}

void on_sales_search_by_customer_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), "Sales Search by Customer");
    gtk_window_set_default_size(GTK_WINDOW(dialog), 600, 350);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->mainWindow));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_window_set_child(GTK_WINDOW(dialog), box);
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Enter customer username");
    gtk_box_append(GTK_BOX(box), entry);
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_box_append(GTK_BOX(box), scrolled);
    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "boxed-list");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);
    GtkWidget *btn = gtk_button_new_with_label("Search");
    gtk_widget_add_css_class(btn, "suggested-action");
    gtk_box_append(GTK_BOX(box), btn);
    g_object_set_data(G_OBJECT(btn), "entry", entry);
    g_object_set_data(G_OBJECT(btn), "scrolled", scrolled);
    g_signal_connect(btn, "clicked", G_CALLBACK(on_sales_search_by_customer_go), app);
    GtkWidget *close_btn = gtk_button_new_with_label("Close");
    gtk_widget_add_css_class(close_btn, "suggested-action");
    gtk_box_append(GTK_BOX(box), close_btn);
    g_signal_connect_swapped(close_btn, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    gtk_window_present(GTK_WINDOW(dialog));
}

void on_sales_summary_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    double total_revenue = 0.0;
    int total_items = 0;
    Sale *p = app->salesList->head;
    while (p) { total_revenue += p->total; total_items += p->qty; p = p->next; }
    char msg[256];
    snprintf(msg, sizeof(msg), "Total revenue: $%.2f\nTotal items sold: %d", total_revenue, total_items);
    show_message_dialog(GTK_WINDOW(app->mainWindow), "Sales Summary", msg, GTK_MESSAGE_INFO);
}

void show_admin_menu(AppData *app) {
    clear_window(app);
    
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_start(vbox, 20);
    gtk_widget_set_margin_end(vbox, 20);
    gtk_widget_set_margin_top(vbox, 20);
    gtk_widget_set_margin_bottom(vbox, 20);
    gtk_window_set_child(GTK_WINDOW(app->mainWindow), vbox);
    
    char welcome[128];
    snprintf(welcome, sizeof(welcome), "Welcome, Admin: %s", app->currentUsername);
    GtkWidget *label = gtk_label_new(welcome);
    gtk_box_append(GTK_BOX(vbox), label);
    
    GtkWidget *separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_append(GTK_BOX(vbox), separator);
    
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_widget_set_hexpand(grid, TRUE);
    gtk_widget_set_vexpand(grid, TRUE);
    gtk_box_append(GTK_BOX(vbox), grid);
    
    GtkWidget *btn_add = gtk_button_new_with_label("Add Product");
    GtkWidget *btn_view = gtk_button_new_with_label("View Products");
    GtkWidget *btn_expiry = gtk_button_new_with_label("View Expiries");
    GtkWidget *btn_restock = gtk_button_new_with_label("Handle Restock");
    GtkWidget *btn_orders = gtk_button_new_with_label("View Orders");
    GtkWidget *btn_process = gtk_button_new_with_label("Process Order");
    GtkWidget *btn_sales = gtk_button_new_with_label("View Sales");
    GtkWidget *btn_sales_name = gtk_button_new_with_label("Sales by Product");
    GtkWidget *btn_sales_customer = gtk_button_new_with_label("Sales by Customer");
    GtkWidget *btn_sales_summary = gtk_button_new_with_label("Sales Summary");
    GtkWidget *btn_logout = gtk_button_new_with_label("Logout");

    gtk_widget_add_css_class(btn_add, "suggested-action");
    gtk_widget_add_css_class(btn_view, "suggested-action");
    gtk_widget_add_css_class(btn_expiry, "suggested-action");
    gtk_widget_add_css_class(btn_restock, "suggested-action");
    gtk_widget_add_css_class(btn_orders, "suggested-action");
    gtk_widget_add_css_class(btn_process, "suggested-action");
    gtk_widget_add_css_class(btn_sales, "suggested-action");
    gtk_widget_add_css_class(btn_sales_name, "suggested-action");
    gtk_widget_add_css_class(btn_sales_customer, "suggested-action");
    gtk_widget_add_css_class(btn_sales_summary, "suggested-action");
    gtk_widget_add_css_class(btn_logout, "destructive-action");
    
    gtk_widget_set_size_request(btn_add, 200, 50);
    gtk_widget_set_size_request(btn_view, 200, 50);
    gtk_widget_set_size_request(btn_expiry, 200, 50);
    gtk_widget_set_size_request(btn_restock, 200, 50);
    gtk_widget_set_size_request(btn_orders, 200, 50);
    gtk_widget_set_size_request(btn_process, 200, 50);
    gtk_widget_set_size_request(btn_sales, 200, 50);
    gtk_widget_set_size_request(btn_sales_name, 200, 50);
    gtk_widget_set_size_request(btn_sales_customer, 200, 50);
    gtk_widget_set_size_request(btn_sales_summary, 200, 50);
    gtk_widget_set_size_request(btn_logout, 200, 50);
    
    gtk_grid_attach(GTK_GRID(grid), btn_add, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_view, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_expiry, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_restock, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_orders, 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_process, 1, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_sales, 0, 3, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_sales_name, 1, 3, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_sales_customer, 0, 4, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_sales_summary, 1, 4, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_logout, 0, 5, 2, 1);
    
    g_signal_connect(btn_add, "clicked", G_CALLBACK(on_add_product_clicked), app);
    g_signal_connect(btn_view, "clicked", G_CALLBACK(on_view_products_clicked), app);
    g_signal_connect(btn_expiry, "clicked", G_CALLBACK(on_view_expiries_clicked), app);
    g_signal_connect(btn_restock, "clicked", G_CALLBACK(on_handle_restock_clicked), app);
    g_signal_connect(btn_orders, "clicked", G_CALLBACK(on_view_orders_clicked), app);
    g_signal_connect(btn_process, "clicked", G_CALLBACK(on_process_order_clicked), app);
    g_signal_connect(btn_sales, "clicked", G_CALLBACK(on_view_sales_clicked), app);
    g_signal_connect(btn_sales_name, "clicked", G_CALLBACK(on_sales_search_by_name_clicked), app);
    g_signal_connect(btn_sales_customer, "clicked", G_CALLBACK(on_sales_search_by_customer_clicked), app);
    g_signal_connect(btn_sales_summary, "clicked", G_CALLBACK(on_sales_summary_clicked), app);
    g_signal_connect(btn_logout, "clicked", G_CALLBACK(on_logout_clicked), app);
}

static void on_search_product_do(GtkWidget *button, gpointer data) {
    AppData *app = (AppData*)data;
    GtkWidget *entry = g_object_get_data(G_OBJECT(button), "entry");
    GtkWidget *scrolled = g_object_get_data(G_OBJECT(button), "scrolled");
    GtkEntryBuffer *buf = gtk_entry_get_buffer(GTK_ENTRY(entry));
    const char *name = gtk_entry_buffer_get_text(buf);

    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "boxed-list");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);

    GtkWidget *header = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(header), 12);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("ID"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Name"), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Qty"), 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Price"), 3, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Expiry"), 4, 0, 1, 1);
    gtk_list_box_append(GTK_LIST_BOX(list), header);

    if (name && strlen(name) > 0) {
        Product *prod = findProductByName(app->productDB, name);
        if (prod) {
            GtkWidget *row = gtk_grid_new();
            gtk_grid_set_column_spacing(GTK_GRID(row), 12);
            char id[16], qty[16], price[32], expiry[16];
            snprintf(id, sizeof(id), "%d", prod->id);
            snprintf(qty, sizeof(qty), "%d", prod->qty);
            snprintf(price, sizeof(price), "$%.2f", prod->price);
            snprintf(expiry, sizeof(expiry), "%d", prod->expiry);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(id), 0, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(prod->name), 1, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(qty), 2, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(price), 3, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(expiry), 4, 0, 1, 1);
            gtk_list_box_append(GTK_LIST_BOX(list), row);
        } else {
            GtkWidget *row = gtk_grid_new();
            gtk_grid_set_column_spacing(GTK_GRID(row), 12);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new("Product not found."), 0, 0, 5, 1);
            gtk_list_box_append(GTK_LIST_BOX(list), row);
        }
    } else {
        GtkWidget *row = gtk_grid_new();
        gtk_grid_set_column_spacing(GTK_GRID(row), 12);
        gtk_grid_attach(GTK_GRID(row), gtk_label_new("Please enter a product name."), 0, 0, 5, 1);
        gtk_list_box_append(GTK_LIST_BOX(list), row);
    }
}

void on_search_product_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;
    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), "Search Product");
    gtk_window_set_default_size(GTK_WINDOW(dialog), 600, 350);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->mainWindow));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(box, 10);
    gtk_widget_set_margin_end(box, 10);
    gtk_widget_set_margin_top(box, 10);
    gtk_widget_set_margin_bottom(box, 10);
    gtk_window_set_child(GTK_WINDOW(dialog), box);

    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Enter product name");
    gtk_box_append(GTK_BOX(box), entry);

    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_box_append(GTK_BOX(box), scrolled);

    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "boxed-list");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);

    GtkWidget *search_btn = gtk_button_new_with_label("Search");
    gtk_widget_add_css_class(search_btn, "suggested-action");
    gtk_box_append(GTK_BOX(box), search_btn);

    GtkWidget *close_btn = gtk_button_new_with_label("Close");
    gtk_widget_add_css_class(close_btn, "suggested-action");
    gtk_box_append(GTK_BOX(box), close_btn);
    g_signal_connect_swapped(close_btn, "clicked", G_CALLBACK(gtk_window_destroy), dialog);

    g_object_set_data(G_OBJECT(search_btn), "entry", entry);
    g_object_set_data(G_OBJECT(search_btn), "scrolled", scrolled);
    g_signal_connect(search_btn, "clicked", G_CALLBACK(on_search_product_do), app);

    gtk_window_present(GTK_WINDOW(dialog));
}

void on_view_purchase_history_clicked(GtkWidget *widget, gpointer data) {
    AppData *app = (AppData*)data;

    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), "Purchase History");
    gtk_window_set_default_size(GTK_WINDOW(dialog), 600, 350);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(app->mainWindow));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_window_set_child(GTK_WINDOW(dialog), box);

    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_box_append(GTK_BOX(box), scrolled);

    GtkWidget *list = gtk_list_box_new();
    gtk_widget_add_css_class(list, "boxed-list");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);

    GtkWidget *header = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(header), 12);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Sale ID"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Product"), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Qty"), 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Total"), 3, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(header), gtk_label_new("Date"), 4, 0, 1, 1);
    gtk_list_box_append(GTK_LIST_BOX(list), header);

    Sale *s = app->salesList->head;
    while (s) {
        if (strcmp(s->customer, app->currentUsername) == 0) {
            GtkWidget *row = gtk_grid_new();
            gtk_grid_set_column_spacing(GTK_GRID(row), 12);
            char sid[16], qty[16], total[32], date[16];
            Product *prod = findProduct(app->productDB, s->product_id);
            snprintf(sid, sizeof(sid), "%d", s->id);
            snprintf(qty, sizeof(qty), "%d", s->qty);
            snprintf(total, sizeof(total), "$%.2f", s->total);
            snprintf(date, sizeof(date), "%d", s->date);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(sid), 0, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(prod ? prod->name : "(deleted)"), 1, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(qty), 2, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(total), 3, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(row), gtk_label_new(date), 4, 0, 1, 1);
            gtk_list_box_append(GTK_LIST_BOX(list), row);
        }
        s = s->next;
    }

    GtkWidget *close_btn = gtk_button_new_with_label("Close");
    gtk_widget_add_css_class(close_btn, "suggested-action");
    gtk_box_append(GTK_BOX(box), close_btn);
    g_signal_connect_swapped(close_btn, "clicked", G_CALLBACK(gtk_window_destroy), dialog);

    gtk_window_present(GTK_WINDOW(dialog));
}

void show_customer_menu(AppData *app) {
    clear_window(app);
    
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_start(vbox, 20);
    gtk_widget_set_margin_end(vbox, 20);
    gtk_widget_set_margin_top(vbox, 20);
    gtk_widget_set_margin_bottom(vbox, 20);
    gtk_window_set_child(GTK_WINDOW(app->mainWindow), vbox);
    
    char welcome[128];
    snprintf(welcome, sizeof(welcome), "Welcome, Customer: %s", app->currentUsername);
    GtkWidget *label = gtk_label_new(welcome);
    gtk_box_append(GTK_BOX(vbox), label);
    
    GtkWidget *separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_append(GTK_BOX(vbox), separator);
    
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_widget_set_hexpand(grid, TRUE);
    gtk_widget_set_vexpand(grid, TRUE);
    gtk_box_append(GTK_BOX(vbox), grid);
    
    GtkWidget *btn_browse = gtk_button_new_with_label("Browse Products");
    GtkWidget *btn_search = gtk_button_new_with_label("Search Product");
    GtkWidget *btn_order = gtk_button_new_with_label("Buy Product");
    GtkWidget *btn_history = gtk_button_new_with_label("Purchasing History");
    GtkWidget *btn_logout = gtk_button_new_with_label("Logout");

    gtk_widget_add_css_class(btn_browse, "suggested-action");
    gtk_widget_add_css_class(btn_search, "suggested-action");
    gtk_widget_add_css_class(btn_order, "suggested-action");
    gtk_widget_add_css_class(btn_history, "suggested-action");
    gtk_widget_add_css_class(btn_logout, "destructive-action");
    
    gtk_widget_set_size_request(btn_browse, 200, 50);
    gtk_widget_set_size_request(btn_search, 200, 50);
    gtk_widget_set_size_request(btn_order, 200, 50);
    gtk_widget_set_size_request(btn_history, 200, 50);
    gtk_widget_set_size_request(btn_logout, 200, 50);
    
    gtk_grid_attach(GTK_GRID(grid), btn_browse, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_search, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_order, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_history, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), btn_logout, 0, 2, 2, 1);
    
    g_signal_connect(btn_browse, "clicked", G_CALLBACK(on_view_products_clicked), app);
    g_signal_connect(btn_search, "clicked", G_CALLBACK(on_search_product_clicked), app);
    g_signal_connect(btn_order, "clicked", G_CALLBACK(on_place_order_clicked), app);
    g_signal_connect(btn_history, "clicked", G_CALLBACK(on_view_purchase_history_clicked), app);
    g_signal_connect(btn_logout, "clicked", G_CALLBACK(on_logout_clicked), app);
}

void show_login_screen(AppData *app) {
    clear_window(app);
    
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 15);
    gtk_widget_set_margin_start(vbox, 30);
    gtk_widget_set_margin_end(vbox, 30);
    gtk_widget_set_margin_top(vbox, 30);
    gtk_widget_set_margin_bottom(vbox, 30);
    gtk_window_set_child(GTK_WINDOW(app->mainWindow), vbox);
    
    // Title
    GtkWidget *title = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(title), "<span size='20000' weight='bold'>Inventory Management System</span>");
    gtk_box_append(GTK_BOX(vbox), title);
    
    // Login form
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_widget_set_halign(grid, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(vbox), grid);
    
    // Username
    GtkWidget *username_label = gtk_label_new("Username:");
    gtk_widget_set_halign(username_label, GTK_ALIGN_END);
    gtk_grid_attach(GTK_GRID(grid), username_label, 0, 0, 1, 1);
    
    GtkWidget *username_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(username_entry), "Enter username");
    gtk_widget_set_size_request(username_entry, 250, -1);
    gtk_grid_attach(GTK_GRID(grid), username_entry, 1, 0, 1, 1);
    
    // Password
    GtkWidget *password_label = gtk_label_new("Password:");
    gtk_widget_set_halign(password_label, GTK_ALIGN_END);
    gtk_grid_attach(GTK_GRID(grid), password_label, 0, 1, 1, 1);
    
    GtkWidget *password_entry = gtk_entry_new();
    gtk_entry_set_visibility(GTK_ENTRY(password_entry), FALSE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(password_entry), "Enter password");
    gtk_widget_set_size_request(password_entry, 250, -1);
    gtk_grid_attach(GTK_GRID(grid), password_entry, 1, 1, 1, 1);
    
    // Buttons
    GtkWidget *button_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_halign(button_box, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(vbox), button_box);
    
    GtkWidget *login_button = gtk_button_new_with_label("Login");
    GtkWidget *register_button = gtk_button_new_with_label("Register");
    
    gtk_widget_add_css_class(login_button, "suggested-action");
    gtk_widget_add_css_class(register_button, "suggested-action");
    
    gtk_widget_set_size_request(login_button, 150, 40);
    gtk_widget_set_size_request(register_button, 150, 40);
    
    gtk_box_append(GTK_BOX(button_box), login_button);
    gtk_box_append(GTK_BOX(button_box), register_button);
    
    // Store entry widgets for callbacks
    g_object_set_data(G_OBJECT(login_button), "username", username_entry);
    g_object_set_data(G_OBJECT(login_button), "password", password_entry);
    g_object_set_data(G_OBJECT(register_button), "username", username_entry);
    g_object_set_data(G_OBJECT(register_button), "password", password_entry);
    
    g_signal_connect(login_button, "clicked", G_CALLBACK(on_login_clicked), app);
    g_signal_connect(register_button, "clicked", G_CALLBACK(on_register_clicked), app);
    
    // Info label
    GtkWidget *info_label = gtk_label_new("Default users: admin/admin, guest/guest");
    gtk_box_append(GTK_BOX(vbox), info_label);
}

static gboolean on_window_close(GtkWindow *window, gpointer data) {
    AppData *app = (AppData*)data;
    
    // Save all data before exit
    saveAllData(app->productDB, app->expHeap, app->orderPQ, app->restockQ, app->salesList, app->auth);
    
    // Cleanup
    freeProductDB(app->productDB);
    freeMinHeap(app->expHeap);
    freePriorityQueue(app->orderPQ);
    freeQueue(app->restockQ);
    freeSalesList(app->salesList);
    freeAuthMap(app->auth);
    
    return FALSE; // Allow window to close
}

static void activate(GtkApplication *gtkapp, gpointer user_data) {
    AppData *app = (AppData*)user_data;
    
    app->mainWindow = gtk_application_window_new(gtkapp);
    gtk_window_set_title(GTK_WINDOW(app->mainWindow), "Inventory Management System");
    gtk_window_set_default_size(GTK_WINDOW(app->mainWindow), 800, 600);

    GtkWidget *header = gtk_header_bar_new();
    GtkWidget *title = gtk_label_new("Inventory Management System");
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(header), title);
    GtkWidget *logout = gtk_button_new();
    GtkWidget *logout_icon = gtk_image_new_from_icon_name("system-log-out-symbolic");
    gtk_button_set_child(GTK_BUTTON(logout), logout_icon);
    gtk_widget_add_css_class(logout, "destructive-action");
    g_signal_connect(logout, "clicked", G_CALLBACK(on_logout_clicked), app);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(header), logout);
    gtk_window_set_titlebar(GTK_WINDOW(app->mainWindow), header);
    
    g_signal_connect(app->mainWindow, "close-request", G_CALLBACK(on_window_close), app);
    
    show_login_screen(app);
    
    gtk_window_present(GTK_WINDOW(app->mainWindow));
}

int main(int argc, char *argv[]) {
    // Initialize data structures
    ProductHashMap productDB;
    MinHeap expHeap;
    PriorityQueue orderPQ;
    Queue restockQ;
    SalesList salesList;
    AuthMap auth;
    
    initProductDB(&productDB);
    initMinHeap(&expHeap);
    initPriorityQueue(&orderPQ);
    initQueue(&restockQ);
    initSalesList(&salesList);
    initAuthMap(&auth);
    
    // Load data from files
    loadAllData(&productDB, &expHeap, &orderPQ, &restockQ, &salesList, &auth);
    
    // Create application data structure
    AppData app = {
        .productDB = &productDB,
        .expHeap = &expHeap,
        .orderPQ = &orderPQ,
        .restockQ = &restockQ,
        .salesList = &salesList,
        .auth = &auth,
        .currentRole = ROLE_CUSTOMER
    };
    
    // Create GTK application
    GtkApplication *gtkapp = gtk_application_new("com.inventory.manager", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(gtkapp, "activate", G_CALLBACK(activate), &app);
    
    int status = g_application_run(G_APPLICATION(gtkapp), argc, argv);
    
    g_object_unref(gtkapp);
    
    return status;
}