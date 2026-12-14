#ifndef GEOMETRY_TEST_CLIENT_H
#define GEOMETRY_TEST_CLIENT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct geometry_test_client geometry_test_client;

typedef struct geometry_test_events {
    int geometry_count;
    int stacking_count;
    int32_t x;
    int32_t y;
    uint32_t width;
    uint32_t height;
    uint32_t place;
    int process_count;
    uint32_t pid;
    bool process_first;
} geometry_test_events;

geometry_test_client *geometry_test_client_connect(int fd, uint32_t version);
void geometry_test_client_destroy(geometry_test_client *client);
void geometry_test_client_flush(geometry_test_client *client);
void geometry_test_client_read(geometry_test_client *client);
bool geometry_test_client_ready(const geometry_test_client *client);
bool geometry_test_client_has_toplevel(const geometry_test_client *client);
void geometry_test_client_follow(geometry_test_client *client);
void geometry_test_client_unfollow(geometry_test_client *client);
const geometry_test_events *geometry_test_client_events(const geometry_test_client *client);

#endif
