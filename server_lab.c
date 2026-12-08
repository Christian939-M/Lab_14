#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#define BUF_SIZE 256
#define MAX_ACCOUNTS 100
#define SERVER_PORT 8080
#define LOG_FILE "transactions.log"

typedef struct {
    char account_id[64];
    double balance;
    int active;
} Account;

static Account accounts[MAX_ACCOUNTS];

static int find_or_create_account(const char *id, double initial_balance)
{
    for (int i = 0; i < MAX_ACCOUNTS; i++) {
        if (accounts[i].active && strcmp(accounts[i].account_id, id) == 0) {
            return i;
        }
    }
    for (int i = 0; i < MAX_ACCOUNTS; i++) {
        if (!accounts[i].active) {
            accounts[i].active = 1;
            snprintf(accounts[i].account_id, sizeof(accounts[i].account_id), "%s", id);
            accounts[i].balance = initial_balance;
            return i;
        }
    }
    return -1;
}

static void write_log(const char *acct, const char *action_desc, double amount, double ending_bal)
{
    FILE *fp = fopen(LOG_FILE, "a");
    if (!fp) {
        perror("fopen log failed");
        return;
    }

    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_str[64];
    strftime(time_str, sizeof(time_str), "%a %b %d %H:%M:%S %Y", tm_info);

    fprintf(fp, "%s\n  - Account: %s - %s of $%.2f. New balance: $%.2f\n",
            time_str, acct, action_desc, amount, ending_bal);
    fclose(fp);
}

int main(void)
{
    int server_fd, client_fd;
    struct sockaddr_in addr;
    int opt = 1;
/
    find_or_create_account("123", 1000.00);

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket failed");
        return 1;
    }

    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(SERVER_PORT);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind failed");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 5) < 0) {
        perror("listen failed");
        close(server_fd);
        return 1;
    }

    printf("Server listening on port %d\n", SERVER_PORT);

    while (1) {
        client_fd = accept(server_fd, NULL, NULL);
        if (client_fd < 0) {
            perror("accept failed");
            continue;
        }
        printf("Accepted connection\n");

        while (1) {
            char buf[BUF_SIZE];
            memset(buf, 0, sizeof(buf));
            ssize_t n = read(client_fd, buf, sizeof(buf) - 1);
            if (n <= 0) {
                break;
            }
            buf[n] = '\0';

            char *sep = strchr(buf, '|');
            if (!sep) {
                const char *err = "Invalid request format.";
                write(client_fd, err, strlen(err) + 1);
                continue;
            }
            *sep = '\0';
            char *acct = buf;
            char *cmd = sep + 1;

            int idx = find_or_create_account(acct, 0.00);
            if (idx < 0) {
                const char *err = "Account table full.";
                write(client_fd, err, strlen(err) + 1);
                continue;
            }

            char resp[BUF_SIZE];
            double amt = 0.0;

            if (strcmp(cmd, "exit") == 0) {
                snprintf(resp, sizeof(resp), "Session ended.");
                write(client_fd, resp, strlen(resp) + 1);
                close(client_fd);
                close(server_fd);
                return 0;
            } else if (strcmp(cmd, "balance") == 0) {
                snprintf(resp, sizeof(resp), "Current balance: $%.2f", accounts[idx].balance);
                write_log(acct, "Balance check", 0.0, accounts[idx].balance);
            } else if (sscanf(cmd, "withdraw %lf", &amt) == 1 && amt > 0.0) {
                if (amt <= accounts[idx].balance) {
                    accounts[idx].balance -= amt;
                    snprintf(resp, sizeof(resp), "Withdrawal of $%.2f successful. New balance: $%.2f",
                             amt, accounts[idx].balance);
                    write_log(acct, "Withdrawal", amt, accounts[idx].balance);
                } else {
                    snprintf(resp, sizeof(resp), "Insufficient funds. Current balance: $%.2f",
                             accounts[idx].balance);
                }
            } else if (sscanf(cmd, "deposit %lf", &amt) == 1 && amt > 0.0) {
                accounts[idx].balance += amt;
                snprintf(resp, sizeof(resp), "Deposit of $%.2f successful. New balance: $%.2f",
                         amt, accounts[idx].balance);
                write_log(acct, "Deposit", amt, accounts[idx].balance);
            } else {
                snprintf(resp, sizeof(resp), "Unknown or invalid command.");
            }

            write(client_fd, resp, strlen(resp) + 1);
        }

        close(client_fd);
    }

    close(server_fd);
    return 0;
}