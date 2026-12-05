#ifndef XFCE_HELPER_CLIENT_H
#define XFCE_HELPER_CLIENT_H

typedef struct helper_events {
    void *self;
    void (*line)(void *self, const char *line);
    void (*stopped)(void *self);
} helper_events;

typedef struct helper_client helper_client;

helper_client *helper_client_create(const helper_events *events);
void helper_client_destroy(helper_client *client);
void helper_client_start(helper_client *client);
void helper_client_send(helper_client *client, const char *line);

#endif
