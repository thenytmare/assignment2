#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netdb.h>

#define PORT 8080
#define BUFFER_SIZE 1024

void print_usage()
{
    printf("Money Transfer Client\n");
    printf("Available commands:\n");
    printf("  BALANCE - Check your balance\n");
    printf("  SEND <username> <amount> - Send money to another user\n");
    printf("  LIST - List all users and their balances\n");
    printf("  HELP - Show this help message\n");
    printf("  QUIT - Exit the program\n");
}

int connect_to_server(const char *hostname)
{
    int sock = 0;
    struct sockaddr_in serv_addr;
    struct hostent *server;
    
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0)
    {
        printf("\nSocket creation error\n");
        return -1;
    }
    
    server = gethostbyname(hostname);
    if (server == NULL)
    {
        printf("\nError: No such host\n");
        return -1;
    }
    
    memset(&serv_addr, '0', sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    memcpy(&serv_addr.sin_addr.s_addr, server->h_addr, server->h_length);
    serv_addr.sin_port = htons(PORT);
    
    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0)
    {
        printf("\nConnection Failed\n");
        return -1;
    }
    
    return sock;
}

int main(int argc, char const *argv[]) 
{
    int sock;
    char buffer[BUFFER_SIZE] = {0};
    char command[BUFFER_SIZE];
    const char *hostname = "localhost";
    
    if (argc > 1) {
        hostname = argv[1];
    }
    
    printf("Connecting to server at %s:%d...\n", hostname, PORT);
    sock = connect_to_server(hostname);
    if (sock < 0) {
        return -1;
    }
    
   
    read(sock, buffer, BUFFER_SIZE);
    printf("%s", buffer);
  
    printf("Username: ");
    fgets(command, sizeof(command), stdin);
    send(sock, command, strlen(command), 0);

    memset(buffer, 0, sizeof(buffer));
    read(sock, buffer, BUFFER_SIZE);
    printf("%s\n", buffer);
    
    if (strstr(buffer, "Error") != NULL) 
    {
        close(sock);
        return -1;
    }
    
    print_usage();
    printf("\n");
    
    while (1) {
        printf("> ");
        fflush(stdout);
        
        if (!fgets(command, sizeof(command), stdin)) 
        {
            break;
        }

        command[strcspn(command, "\n")] = 0;
        
        if (strlen(command) == 0) {
            continue;
        }
        
        send(sock, command, strlen(command), 0);
        
        if (strcasecmp(command, "QUIT") == 0)
        {
            break;
        }
        
        memset(buffer, 0, sizeof(buffer));
        int bytes_read = read(sock, buffer, BUFFER_SIZE - 1);
        if (bytes_read > 0) 
        {
            printf("%s\n", buffer);
        }
    }
    
    close(sock);
    printf("Disconnected from server.\n");
    return 0;
}
