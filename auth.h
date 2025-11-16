#ifndef AUTH_H
#define AUTH_H

#include <stdio.h>

#define AUTH_MAP_SIZE 257

typedef enum {
    ROLE_CUSTOMER = 0,
    ROLE_ADMIN = 1
} Role;

typedef struct AuthEntry {
    char username[64];
    char password[128];
    Role role;
    int is_vip;
    struct AuthEntry *next;
} AuthEntry;

typedef struct {
    AuthEntry *buckets[AUTH_MAP_SIZE];
} AuthMap;

void initAuthMap(AuthMap *map);
void freeAuthMap(AuthMap *map);
int registerUser(AuthMap *map, const char *username, const char *password, Role role);
int loginUser(AuthMap *map, const char *username, const char *password, Role *outRole);
AuthEntry* findAuth(AuthMap *map, const char *username);

int saveAuthToFile(AuthMap *map, FILE *f);
int loadAuthFromFile(AuthMap *map, FILE *f);

#endif