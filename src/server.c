#include <stdio.h>
#include <unistd.h>
#include <sys/socket.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>

#include "socket.h"
#include "http.h"
#include "dns.h"

static void handle_client(int client_fd) {
    for (;;) {
        char buffer[1024];
        // move socket connection outside loop. we are going to reuse one socket for multiple request.
        if (socket_receive_http_message(client_fd, buffer, sizeof(buffer)) <= 0)
            break;

        HttpRequest req = {0};
        if (request_deserialize(buffer, &req) < 0) break;
        // printf("[pid %ld] %s %s\n", (long)getpid(), req.method, req.path);
        // fflush(stdout);

        int close_after_response = req.connection != NULL &&
            strcmp(req.connection, "close") == 0;
        HttpResponse response = {0};
        response.status_code = 200;
        response.reason_phrase = "OK";
        response.content_type = "text/plain";
        response.connection = close_after_response ? "close" : "keep-alive";
        response.body = "this is a response from the server";
        char response_buffer[1024];
        if (response_serialize(response_buffer, sizeof(response_buffer), &response) < 0 ||
            socket_send_all(client_fd, response_buffer) < 0)
            break;
            // if the client sends Connection: close then we will close the socket and kill the child process.
        if (close_after_response) break;
    }
    close(client_fd);
}

int main(void) {
    int port = 3000;
    int server_fd = create_server_socket(port);
    const char *dns_server_ip = getenv("DNS_SERVER_IP");
    int attempt;
    for (attempt = 0; attempt < 10; attempt++) {
        if (dns_register(dns_server_ip, "server") == 0) break;
        puts("could not register with DNS yet; retrying");
        if (attempt < 9) sleep(1);
    }
    if (attempt == 10) {
        fprintf(stderr, "DNS registration timed out\n");
        close(server_fd);
        return 1;
    }

    signal(SIGCHLD, SIG_IGN); // this setting lets the os clean up child processes automatically preventing zombie processes
    for (;;){
        int client_fd = accept(server_fd, NULL, NULL);
        if (client_fd < 0) {
            perror("accept failed");
            close(server_fd);
            return 1;
        }

        pid_t child = fork(); // creates a child process
        if (child == 0) {
            close(server_fd);
            handle_client(client_fd);
            return 0;
        } else if (child < 0) {
            perror("fork failed");
            close(client_fd);
        } else {
            close(client_fd);
        }
    }
    close(server_fd);
    return 0;
}
