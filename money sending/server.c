#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>

#define PORT 8080
#define MAX_CLIENTS 10
#define BUFFER_SIZE 1024

typedef struct {
    char username[50];
    double balance;
} User;

typedef struct {
    int socket;
    char username[50];
} Client;

User users[] = {
    {"alice", 1000.0},
    {"bob", 500.0},
    {"charlie", 750.0},
    {"", 0.0} // Terminator
};

Client clients[MAX_CLIENTS];
pthread_mutex_t users_mutex = PTHREAD_MUTEX_INITIALIZER;

double get_balance(const char *username) {
    pthread_mutex_lock(&users_mutex);
    for (int i = 0; users[i].username[0] != '\0'; i++) {
        if (strcmp(users[i].username, username) == 0) {
            double balance = users[i].balance;
            pthread_mutex_unlock(&users_mutex);
            return balance;
        }
    }
    pthread_mutex_unlock(&users_mutex);
    return -1.0; // User not found
}

int update_balance(const char *username, double amount) {
    pthread_mutex_lock(&users_mutex);
    for (int i = 0; users[i].username[0] != '\0'; i++) {
        if (strcmp(users[i].username, username) == 0) {
            users[i].balance += amount;
            pthread_mutex_unlock(&users_mutex);
            return 1; // Success
        }
    }
    pthread_mutex_unlock(&users_mutex);
    return 0; // User not found
}

int transfer_money(const char *from, const char *to, double amount) {
    if (amount <= 0) return 0;
    
    pthread_mutex_lock(&users_mutex);
    
    User *from_user = NULL, *to_user = NULL;
    for (int i = 0; users[i].username[0] != '\0'; i++) {
        if (strcmp(users[i].username, from) == 0) from_user = &users[i];
        if (strcmp(users[i].username, to) == 0) to_user = &users[i];
    }
    
    if (!from_user || !to_user || from_user->balance < amount) {
        pthread_mutex_unlock(&users_mutex);
        return 0;
    }
    
    from_user->balance -= amount;
    to_user->balance += amount;
    
    pthread_mutex_unlock(&users_mutex);
    return 1;
}

void handle_command(int client_socket, const char *command, const char *username) {
    char response[BUFFER_SIZE];
    char cmd[20], param1[50];
    double amount;
    
    if (sscanf(command, "%s", cmd) == 1) {
        if (strcmp(cmd, "BALANCE") == 0) {
            double balance = get_balance(username);
            if (balance >= 0) {
                snprintf(response, sizeof(response), "Your balance: $%.2f", balance);
            } else {
                snprintf(response, sizeof(response), "Error: User not found");
            }
        }
        else if (sscanf(command, "SEND %s %lf", param1, &amount) == 2) {
            if (transfer_money(username, param1, amount)) {
                snprintf(response, sizeof(response), 
                         "Successfully sent $%.2f to %s. New balance: $%.2f", 
                         amount, param1, get_balance(username));
            } else {
                snprintf(response, sizeof(response), 
                         "Transfer failed. Check recipient exists and you have sufficient funds.");
            }
        }
        else if (strcmp(cmd, "LIST") == 0) {
            pthread_mutex_lock(&users_mutex);
            strcpy(response, "Available users:\n");
            for (int i = 0; users[i].username[0] != '\0'; i++) {
                char user_info[100];
                snprintf(user_info, sizeof(user_info), "- %s: $%.2f\n", 
                        users[i].username, users[i].balance);
                strcat(response, user_info);
            }
            pthread_mutex_unlock(&users_mutex);
        }
        else if (strcmp(cmd, "HELP") == 0) {
            strcpy(response, "Available commands:\n"
                   "BALANCE - Check your balance\n"
                   "SEND <username> <amount> - Send money to user\n"
                   "LIST - List all users and balances\n"
                   "HELP - Show this help\n"
                   "QUIT - Disconnect");
        }
        else if (strcmp(cmd, "QUIT") == 0) {
            strcpy(response, "Goodbye!");
        }
        else {
            strcpy(response, "Unknown command. Type HELP for available commands.");
        }
    }
    
    send(client_socket, response, strlen(response), 0);
}

void *handle_client(void *arg) {
    int client_socket = *(int *)arg;
    char buffer[BUFFER_SIZE];
    char username[50];
    
    // Authentication
    send(client_socket, "Enter username: ", 16, 0);
    int bytes_read = recv(client_socket, username, sizeof(username) - 1, 0);
    if (bytes_read <= 0) {
        close(client_socket);
        return NULL;
    }
    username[bytes_read - 1] = '\0'; // Remove newline
    
    if (get_balance(username) < 0) {
        send(client_socket, "Error: User not found. Disconnecting.", 38, 0);
        close(client_socket);
        return NULL;
    }
    
    printf("User %s connected\n", username);
    send(client_socket, "Authentication successful. Type HELP for commands.", 49, 0);
    
    while (1) {
        bytes_read = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
        if (bytes_read <= 0) break;
        
        buffer[bytes_read] = '\0';
        if (strncmp(buffer, "QUIT", 4) == 0) break;
        
        handle_command(client_socket, buffer, username);
    }
    
    printf("User %s disconnected\n", username);
    close(client_socket);
    return NULL;
}

int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int opt = 1;
    int addrlen = sizeof(address);
    
    // Create socket
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }
    
    // Set socket options
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
        perror("setsockopt");
        exit(EXIT_FAILURE);
    }
    
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);
    
    // Bind socket
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }
    
    // Listen for connections
    if (listen(server_fd, 3) < 0) {
        perror("listen");
        exit(EXIT_FAILURE);
    }
    
    printf("Money Transfer Server running on port %d\n", PORT);
    printf("Available users:\n");
    for (int i = 0; users[i].username[0] != '\0'; i++) {
        printf("- %s: $%.2f\n", users[i].username, users[i].balance);
    }
    
    while (1) {
        if ((new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen)) < 0) {
            perror("accept");
            continue;
        }
        
        printf("New connection from %s\n", inet_ntoa(address.sin_addr));
        
        pthread_t thread_id;
        int *client_socket = malloc(sizeof(int));
        *client_socket = new_socket;
        
        if (pthread_create(&thread_id, NULL, handle_client, (void*)client_socket) < 0) {
            perror("could not create thread");
            close(new_socket);
            free(client_socket);
        }
        
        pthread_detach(thread_id);
    }
    
    return 0;
}
