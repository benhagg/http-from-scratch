#include <stdio.h>
#include <unistd.h>
#include <sys/socket.h>
#include <signal.h>
#include <stdlib.h>

#include "socket.h"
#include "http.h"
#include "dns.h"

static void handle_client(int client_fd) {
    char buffer[1024]; // we need a buffer for each client. this func is called in each child process so we can have concurrent clients with separate buffers
    size_t total = 0;
    ssize_t received;

    // append to buffer until full or no more data
    while ((received = recv(client_fd, buffer + total, sizeof(buffer) - total - 1, 0)) > 0) {
        total += (size_t)received;
        if (total == sizeof(buffer) - 1){
            puts("buffer full");
            break;
        }
    }
    if (received < 0) perror("recv failed");
    buffer[total] = '\0';

    // deserialize after we have the full request.
    HttpRequest req = {0};
    if (total > 0 && request_deserialize(buffer, &req) == 0)
        printf("[pid %ld] %s %s\n", (long)getpid(), req.method, req.path);
    fflush(stdout);

    HttpResponse response = {0};
    response.status_code = 200;
    response.reason_phrase = "OK";
    response.content_type = "text/plain";
    response.body = "this is a response from the server";
    char response_buffer[1024];
    if (response_serialize(response_buffer, sizeof(response_buffer), &response) < 0 ||
        socket_send_all(client_fd, response_buffer) < 0)
        perror("failed to send HTTP response");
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
