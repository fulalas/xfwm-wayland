#ifndef WINDOW_MENU_TEST_CLIENT_H
#define WINDOW_MENU_TEST_CLIENT_H

#include <stdbool.h>
#include <stdint.h>

enum {
    WINDOW_MENU_TEST_TEXT_MAX = 2048,
};

typedef struct window_menu_test_client window_menu_test_client;

typedef struct window_menu_test_event {
    bool focused;
    bool has_service;
    bool has_path;
    uint32_t pid;
    uint32_t x11_window;
    char app_id[WINDOW_MENU_TEST_TEXT_MAX];
    char title[WINDOW_MENU_TEST_TEXT_MAX];
    char service[WINDOW_MENU_TEST_TEXT_MAX];
    char path[WINDOW_MENU_TEST_TEXT_MAX];
} window_menu_test_event;

window_menu_test_client *window_menu_test_client_connect(int fd);
void window_menu_test_client_destroy(window_menu_test_client *client);
void window_menu_test_client_flush(window_menu_test_client *client);
void window_menu_test_client_read(window_menu_test_client *client);
bool window_menu_test_client_ready(const window_menu_test_client *client);
uint32_t window_menu_test_client_create_surface(window_menu_test_client *client);
void window_menu_test_client_attach_menu(window_menu_test_client *client, const char *service,
                                         const char *path);
void window_menu_test_client_release_menu(window_menu_test_client *client);
int window_menu_test_client_event_count(const window_menu_test_client *client);
const window_menu_test_event *window_menu_test_client_last_event(
    const window_menu_test_client *client);

#endif
