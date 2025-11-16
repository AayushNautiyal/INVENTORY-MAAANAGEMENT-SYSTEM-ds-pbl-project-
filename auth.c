#include "auth.h"
#include <stdlib.h>
#include <string.h>

static unsigned long hash_str(const char *str) {
    unsigned long hash = 5381;
    int c;
    while ((c = *str++)) hash = ((hash << 5) + hash) + c;
    return hash;
}

void initAuthMap(AuthMap *map) {
    for (int i = 0; i < AUTH_MAP_SIZE; ++i) map->buckets[i] = NULL;
}

void freeAuthMap(AuthMap *map) {
    for (int i = 0; i < AUTH_MAP_SIZE; ++i) {
        AuthEntry *e = map->buckets[i];
        while (e) { AuthEntry *t = e; e = e->next; free(t); }
        map->buckets[i] = NULL;
    }
}

AuthEntry* findAuth(AuthMap *map, const char *username) {
    unsigned long h = hash_str(username) % AUTH_MAP_SIZE;
    AuthEntry *e = map->buckets[h];
    while (e) {
        if (strcmp(e->username, username) == 0) return e;
        e = e->next;
    }
    return NULL;
}

int registerUser(AuthMap *map, const char *username, const char *password, Role role) {
    if (findAuth(map, username)) return 0;
    unsigned long h = hash_str(username) % AUTH_MAP_SIZE;
    AuthEntry *e = (AuthEntry*)malloc(sizeof(AuthEntry));
    strncpy(e->username, username, sizeof(e->username)-1); e->username[sizeof(e->username)-1]=0;
    strncpy(e->password, password, sizeof(e->password)-1); e->password[sizeof(e->password)-1]=0;
    e->role = role;
    e->is_vip = 0;
    e->next = map->buckets[h];
    map->buckets[h] = e;
    return 1;
}

int loginUser(AuthMap *map, const char *username, const char *password, Role *outRole) {
    AuthEntry *e = findAuth(map, username);
    if (!e) return 0;
    if (strcmp(e->password, password) != 0) return 0;
    if (outRole) *outRole = e->role;
    return 1;
}

int saveAuthToFile(AuthMap *map, FILE *f) {
    if (!f) return 0;
    unsigned int magic = 0x41555431;
    if (fwrite(&magic, sizeof(magic), 1, f) != 1) return 0;
    unsigned int count = 0;
    for (int i=0;i<AUTH_MAP_SIZE;i++) {
        AuthEntry *e = map->buckets[i];
        while (e) { count++; e = e->next; }
    }
    if (fwrite(&count, sizeof(count), 1, f) != 1) return 0;
    for (int i=0;i<AUTH_MAP_SIZE;i++) {
        AuthEntry *e = map->buckets[i];
        while (e) {
            if (fwrite(e->username, sizeof(e->username), 1, f) != 1) return 0;
            if (fwrite(e->password, sizeof(e->password), 1, f) != 1) return 0;
            if (fwrite(&e->role, sizeof(e->role), 1, f) != 1) return 0;
            if (fwrite(&e->is_vip, sizeof(e->is_vip), 1, f) != 1) return 0;
            e = e->next;
        }
    }
    return 1;
}

int loadAuthFromFile(AuthMap *map, FILE *f) {
    if (!f) return 0;
    initAuthMap(map);
    unsigned int magic = 0;
    long pos = ftell(f);
    if (fread(&magic, sizeof(magic), 1, f) != 1) return 0;
    if (magic == 0x41555431) {
        unsigned int count = 0;
        if (fread(&count, sizeof(count), 1, f) != 1) return 0;
        for (unsigned int i=0;i<count;i++) {
            char username[64];
            char password[128];
            Role role;
            int is_vip;
            if (fread(username, sizeof(username), 1, f) != 1) return 0;
            if (fread(password, sizeof(password), 1, f) != 1) return 0;
            if (fread(&role, sizeof(role), 1, f) != 1) return 0;
            if (fread(&is_vip, sizeof(is_vip), 1, f) != 1) return 0;
            registerUser(map, username, password, role);
            AuthEntry *e = findAuth(map, username);
            if (e) e->is_vip = is_vip;
        }
        return 1;
    } else {
        fseek(f, pos, SEEK_SET);
        unsigned int count = 0;
        if (fread(&count, sizeof(count), 1, f) != 1) return 0;
        for (unsigned int i=0;i<count;i++) {
            char username[64];
            char password[128];
            Role role;
            if (fread(username, sizeof(username), 1, f) != 1) return 0;
            if (fread(password, sizeof(password), 1, f) != 1) return 0;
            if (fread(&role, sizeof(role), 1, f) != 1) return 0;
            registerUser(map, username, password, role);
        }
        return 1;
    }
}