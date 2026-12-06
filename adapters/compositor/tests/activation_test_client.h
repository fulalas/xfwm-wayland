#ifndef ACTIVATION_TEST_CLIENT_H
#define ACTIVATION_TEST_CLIENT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct activation_test_client activation_test_client;

activation_test_client *activation_test_client_connect(int fd);
void activation_test_client_destroy(activation_test_client *client);
void activation_test_client_flush(activation_test_client *client);
void activation_test_client_read(activation_test_client *client);
bool activation_test_client_ready(const activation_test_client *client);
void activation_test_client_request_token(activation_test_client *client, bool with_serial,
                                          uint32_t serial, bool lost_surface);
void activation_test_client_activate(activation_test_client *client);
const char *activation_test_client_token(const activation_test_client *client);

#endif
