#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#define BUF_SIZE 256
#define SERVER_IP "10.100.9.16"
#define SERVER_PORT 8080

static void trim_newline(char *s)
{
    size_t len = strlen(s);
    if (len > 0 && s[len - 1] == '\n') {
        s[len - 1] = '\0';
    }
}

int main(void)
{
    int sock;
    struct sockaddr_in server_addr;
    char account[BUF_SIZE];
    char cmd[BUF_SIZE];
    char msg[BUF_SIZE];
    char resp[BUF_SIZE];

    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket failed");
        return 1;
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    if (inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr) <= 0) {
        perror("invalid server IP");
        close(sock);
        return 1;
    }

    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect failed");
        close(sock);
        return 1;
    }

    printf("Enter account number: ");
    if (!fgets(account, sizeof(account), stdin)) {
        close(sock);
        return 1;
    }
    trim_newline(account);

    while (1) {
        printf("Enter command (withdraw <amount>, deposit <amount>, balance, exit): ");
        if (!fgets(cmd, sizeof(cmd), stdin)) {
            break;
        }
        trim_newline(cmd);

        snprintf(msg, sizeof(msg), "%s|%s", account, cmd);
        if (write(sock, msg, strlen(msg) + 1) < 0) {
            perror("write failed");
            break;
        }

        memset(resp, 0, sizeof(resp));
        ssize_t n = read(sock, resp, sizeof(resp) - 1);
        if (n <= 0) {
            printf("Server closed connection.\n");
            break;
        }
        resp[n] = '\0';
        printf("Server response: %s\n", resp);

        if (strcmp(cmd, "exit") == 0) {
            break;
        }
    }

    close(sock);
    return 0;
}