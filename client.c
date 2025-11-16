#include "common.h"

// Global client data
char username[MAX_USERNAME_LEN];
char nm_ip[INET_ADDRSTRLEN];
int nm_port;
int client_id = -1;

// Function declarations
int connect_to_nm();
int connect_to_ss(const char* ip, int port);
void parse_command(char* command);
void cmd_view(char* args);
void cmd_read(char* filename);
void cmd_create(char* filename);
void cmd_write(char* args);
void cmd_delete(char* filename);
void cmd_info(char* filename);
void cmd_stream(char* filename);
void cmd_undo(char* filename);
void cmd_list();
void cmd_addaccess(char* args);
void cmd_remaccess(char* args);
void cmd_exec(char* filename);
void print_help();

int main(int argc, char* argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <nm_ip> <nm_port>\n", argv[0]);
        exit(1);
    }
    
    strcpy(nm_ip, argv[1]);
    nm_port = atoi(argv[2]);
    
    // Get username
    printf("Enter username: ");
    fflush(stdout);
    scanf("%s", username);
    getchar(); // consume newline
    
    // Register with Name Server
    int nm_sock = connect_to_nm();
    Request req = {0};
    req.op_code = OP_REGISTER_CLIENT;
    strcpy(req.username, username);
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    if (resp.status != SUCCESS) {
        fprintf(stderr, "Registration failed: %s\n", resp.message);
        close(nm_sock);
        exit(1);
    }
    
    printf("%s\n", resp.message);
    sscanf(resp.message, "Client registered with ID: %d", &client_id);
    close(nm_sock);
    
    printf("\nWelcome to DOCS++ OSN - Distributed File System\n");
    printf("Type 'help' for available commands\n\n");
    
    // Command loop
    char command[MAX_BUFFER_SIZE];
    while (1) {
        printf("Client: ");
        fflush(stdout);
        
        if (fgets(command, sizeof(command), stdin) == NULL) {
            break;
        }
        
        // Remove newline
        command[strcspn(command, "\n")] = 0;
        
        if (strlen(command) == 0) continue;
        
        if (strcmp(command, "exit") == 0 || strcmp(command, "quit") == 0) {
            break;
        }
        
        parse_command(command);
    }
    
    printf("Goodbye!\n");
    return 0;
}

int connect_to_nm() {
    int sockfd;
    struct sockaddr_in nm_addr;
    
    if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("Socket creation failed");
        exit(1);
    }
    
    memset(&nm_addr, 0, sizeof(nm_addr));
    nm_addr.sin_family = AF_INET;
    nm_addr.sin_port = htons(nm_port);
    inet_pton(AF_INET, nm_ip, &nm_addr.sin_addr);
    
    if (connect(sockfd, (struct sockaddr*)&nm_addr, sizeof(nm_addr)) < 0) {
        perror("Connection to Name Server failed");
        exit(1);
    }
    
    return sockfd;
}

int connect_to_ss(const char* ip, int port) {
    int sockfd;
    struct sockaddr_in ss_addr;
    
    if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("Socket creation failed");
        return -1;
    }
    
    memset(&ss_addr, 0, sizeof(ss_addr));
    ss_addr.sin_family = AF_INET;
    ss_addr.sin_port = htons(port);
    inet_pton(AF_INET, ip, &ss_addr.sin_addr);
    
    if (connect(sockfd, (struct sockaddr*)&ss_addr, sizeof(ss_addr)) < 0) {
        perror("Connection to Storage Server failed");
        return -1;
    }
    
    return sockfd;
}

void parse_command(char* command) {
    char cmd[64];
    char args[MAX_BUFFER_SIZE];
    
    // Split command and arguments
    sscanf(command, "%s", cmd);
    char* args_ptr = command + strlen(cmd);
    while (*args_ptr == ' ') args_ptr++;
    strcpy(args, args_ptr);
    
    if (strcmp(cmd, "VIEW") == 0) {
        cmd_view(args);
    } else if (strcmp(cmd, "READ") == 0) {
        cmd_read(args);
    } else if (strcmp(cmd, "CREATE") == 0) {
        cmd_create(args);
    } else if (strcmp(cmd, "WRITE") == 0) {
        cmd_write(args);
    } else if (strcmp(cmd, "DELETE") == 0) {
        cmd_delete(args);
    } else if (strcmp(cmd, "INFO") == 0) {
        cmd_info(args);
    } else if (strcmp(cmd, "STREAM") == 0) {
        cmd_stream(args);
    } else if (strcmp(cmd, "UNDO") == 0) {
        cmd_undo(args);
    } else if (strcmp(cmd, "LIST") == 0) {
        cmd_list();
    } else if (strcmp(cmd, "ADDACCESS") == 0) {
        cmd_addaccess(args);
    } else if (strcmp(cmd, "REMACCESS") == 0) {
        cmd_remaccess(args);
    } else if (strcmp(cmd, "EXEC") == 0) {
        cmd_exec(args);
    } else if (strcmp(cmd, "help") == 0) {
        print_help();
    } else {
        printf("Unknown command. Type 'help' for available commands.\n");
    }
}

void cmd_view(char* args) {
    int nm_sock = connect_to_nm();
    
    Request req = {0};
    req.op_code = OP_VIEW;
    strcpy(req.username, username);
    strcpy(req.filename, args); // May contain flags like -a, -l
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    if (resp.status == SUCCESS) {
        printf("%s", resp.message);
    } else {
        printf("Error: %s\n", resp.message);
    }
    
    close(nm_sock);
}

void cmd_read(char* filename) {
    // First get SS info from NM
    int nm_sock = connect_to_nm();
    
    Request req = {0};
    req.op_code = OP_READ;
    strcpy(req.username, username);
    strcpy(req.filename, filename);
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    if (resp.status != SUCCESS) {
        printf("Error: %s\n", resp.message);
        close(nm_sock);
        return;
    }
    
    char ss_ip[INET_ADDRSTRLEN];
    int ss_port;
    strcpy(ss_ip, resp.ss_ip);
    ss_port = resp.ss_port;
    close(nm_sock);
    
    // Connect to SS and read
    int ss_sock = connect_to_ss(ss_ip, ss_port);
    if (ss_sock < 0) {
        printf("Failed to connect to storage server\n");
        return;
    }
    
    req.op_code = OP_READ;
    send_request(ss_sock, &req);
    recv_response(ss_sock, &resp);
    
    if (resp.status == SUCCESS) {
        printf("%s\n", resp.message);
    } else {
        printf("Error: %s\n", resp.message);
    }
    
    close(ss_sock);
}

void cmd_create(char* filename) {
    int nm_sock = connect_to_nm();
    
    Request req = {0};
    req.op_code = OP_CREATE;
    strcpy(req.username, username);
    strcpy(req.filename, filename);
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    if (resp.status != SUCCESS) {
        printf("Error: %s\n", resp.message);
        close(nm_sock);
        return;
    }
    
    char ss_ip[INET_ADDRSTRLEN];
    int ss_port;
    strcpy(ss_ip, resp.ss_ip);
    ss_port = resp.ss_port;
    close(nm_sock);
    
    // Connect to SS and create
    int ss_sock = connect_to_ss(ss_ip, ss_port);
    if (ss_sock < 0) {
        printf("Failed to connect to storage server\n");
        return;
    }
    
    req.op_code = OP_CREATE;
    send_request(ss_sock, &req);
    recv_response(ss_sock, &resp);
    
    printf("%s\n", resp.message);
    close(ss_sock);
}

void cmd_write(char* args) {
    char filename[MAX_FILENAME_LEN];
    int sent_idx, word_idx;
    char content[MAX_BUFFER_SIZE];
    
    // Parse: WRITE <filename> <sentence_index> <word_index> <content>
    char* token = strtok(args, " ");
    if (!token) {
        printf("Usage: WRITE <filename> <sentence_index> <word_index> <content>\n");
        return;
    }
    strcpy(filename, token);
    
    token = strtok(NULL, " ");
    if (!token) {
        printf("Usage: WRITE <filename> <sentence_index> <word_index> <content>\n");
        return;
    }
    sent_idx = atoi(token);
    
    token = strtok(NULL, " ");
    if (!token) {
        printf("Usage: WRITE <filename> <sentence_index> <word_index> <content>\n");
        return;
    }
    word_idx = atoi(token);
    
    token = strtok(NULL, "");
    if (!token) {
        printf("Usage: WRITE <filename> <sentence_index> <word_index> <content>\n");
        return;
    }
    strcpy(content, token);
    
    // Get SS info
    int nm_sock = connect_to_nm();
    Request req = {0};
    req.op_code = OP_WRITE;
    strcpy(req.username, username);
    strcpy(req.filename, filename);
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    if (resp.status != SUCCESS) {
        printf("Error: %s\n", resp.message);
        close(nm_sock);
        return;
    }
    
    char ss_ip[INET_ADDRSTRLEN];
    int ss_port;
    strcpy(ss_ip, resp.ss_ip);
    ss_port = resp.ss_port;
    close(nm_sock);
    
    // Connect to SS
    int ss_sock = connect_to_ss(ss_ip, ss_port);
    if (ss_sock < 0) {
        printf("Failed to connect to storage server\n");
        return;
    }
    
    req.op_code = OP_WRITE;
    req.sentence_index = sent_idx;
    req.word_index = word_idx;
    strcpy(req.data, content);
    
    send_request(ss_sock, &req);
    recv_response(ss_sock, &resp);
    
    printf("%s\n", resp.message);
    
    // Send ETIIRM
    if (resp.status == SUCCESS) {
        printf("Client: ETIIRM\n");
        req.op_code = OP_ETIIRM;
        send_request(ss_sock, &req);
    }
    
    close(ss_sock);
}

void cmd_delete(char* filename) {
    int nm_sock = connect_to_nm();
    
    Request req = {0};
    req.op_code = OP_DELETE;
    strcpy(req.username, username);
    strcpy(req.filename, filename);
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    if (resp.status != SUCCESS) {
        printf("Error: %s\n", resp.message);
        close(nm_sock);
        return;
    }
    
    char ss_ip[INET_ADDRSTRLEN];
    int ss_port;
    strcpy(ss_ip, resp.ss_ip);
    ss_port = resp.ss_port;
    close(nm_sock);
    
    // Connect to SS
    int ss_sock = connect_to_ss(ss_ip, ss_port);
    if (ss_sock < 0) {
        printf("Failed to connect to storage server\n");
        return;
    }
    
    req.op_code = OP_DELETE;
    send_request(ss_sock, &req);
    recv_response(ss_sock, &resp);
    
    printf("%s\n", resp.message);
    close(ss_sock);
}

void cmd_info(char* filename) {
    int nm_sock = connect_to_nm();
    
    Request req = {0};
    req.op_code = OP_INFO;
    strcpy(req.username, username);
    strcpy(req.filename, filename);
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    if (resp.status == SUCCESS) {
        printf("%s\n", resp.message);
    } else {
        printf("Error: %s\n", resp.message);
    }
    
    close(nm_sock);
}

void cmd_stream(char* filename) {
    // Get SS info
    int nm_sock = connect_to_nm();
    Request req = {0};
    req.op_code = OP_STREAM;
    strcpy(req.username, username);
    strcpy(req.filename, filename);
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    if (resp.status != SUCCESS) {
        printf("Error: %s\n", resp.message);
        close(nm_sock);
        return;
    }
    
    char ss_ip[INET_ADDRSTRLEN];
    int ss_port;
    strcpy(ss_ip, resp.ss_ip);
    ss_port = resp.ss_port;
    close(nm_sock);
    
    // Connect to SS
    int ss_sock = connect_to_ss(ss_ip, ss_port);
    if (ss_sock < 0) {
        printf("Failed to connect to storage server\n");
        return;
    }
    
    req.op_code = OP_STREAM;
    send_request(ss_sock, &req);
    
    // Receive streaming words
    while (1) {
        recv_response(ss_sock, &resp);
        
        if (strcmp(resp.message, "STOP") == 0) {
            printf("\n");
            break;
        }
        
        printf("%s ", resp.message);
        fflush(stdout);
    }
    
    close(ss_sock);
}

void cmd_undo(char* filename) {
    // Get SS info
    int nm_sock = connect_to_nm();
    Request req = {0};
    req.op_code = OP_UNDO;
    strcpy(req.username, username);
    strcpy(req.filename, filename);
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    if (resp.status != SUCCESS) {
        printf("Error: %s\n", resp.message);
        close(nm_sock);
        return;
    }
    
    char ss_ip[INET_ADDRSTRLEN];
    int ss_port;
    strcpy(ss_ip, resp.ss_ip);
    ss_port = resp.ss_port;
    close(nm_sock);
    
    // Connect to SS
    int ss_sock = connect_to_ss(ss_ip, ss_port);
    if (ss_sock < 0) {
        printf("Failed to connect to storage server\n");
        return;
    }
    
    req.op_code = OP_UNDO;
    send_request(ss_sock, &req);
    recv_response(ss_sock, &resp);
    
    printf("%s\n", resp.message);
    close(ss_sock);
}

void cmd_list() {
    int nm_sock = connect_to_nm();
    
    Request req = {0};
    req.op_code = OP_LIST_USERS;
    strcpy(req.username, username);
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    if (resp.status == SUCCESS) {
        printf("%s", resp.message);
    } else {
        printf("Error: %s\n", resp.message);
    }
    
    close(nm_sock);
}

void cmd_addaccess(char* args) {
    char filename[MAX_FILENAME_LEN];
    char flag[8];
    char target_user[MAX_USERNAME_LEN];
    
    // Parse: ADDACCESS -R|-W <filename> <username>
    if (sscanf(args, "%s %s %s", flag, filename, target_user) != 3) {
        printf("Usage: ADDACCESS -R|-W <filename> <username>\n");
        return;
    }
    
    int access_type = ACCESS_READ;
    if (strcmp(flag, "-W") == 0) {
        access_type = ACCESS_WRITE;
    }
    
    int nm_sock = connect_to_nm();
    
    Request req = {0};
    req.op_code = OP_ADD_ACCESS;
    strcpy(req.username, username);
    strcpy(req.filename, filename);
    strcpy(req.data, target_user);
    req.sentence_index = access_type;
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    printf("%s\n", resp.message);
    close(nm_sock);
}

void cmd_remaccess(char* args) {
    char filename[MAX_FILENAME_LEN];
    char target_user[MAX_USERNAME_LEN];
    
    // Parse: REMACCESS <filename> <username>
    if (sscanf(args, "%s %s", filename, target_user) != 2) {
        printf("Usage: REMACCESS <filename> <username>\n");
        return;
    }
    
    int nm_sock = connect_to_nm();
    
    Request req = {0};
    req.op_code = OP_REM_ACCESS;
    strcpy(req.username, username);
    strcpy(req.filename, filename);
    strcpy(req.data, target_user);
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    printf("%s\n", resp.message);
    close(nm_sock);
}

void cmd_exec(char* filename) {
    // Get SS info
    int nm_sock = connect_to_nm();
    Request req = {0};
    req.op_code = OP_EXEC;
    strcpy(req.username, username);
    strcpy(req.filename, filename);
    
    send_request(nm_sock, &req);
    
    Response resp;
    recv_response(nm_sock, &resp);
    
    if (resp.status != SUCCESS) {
        printf("Error: %s\n", resp.message);
        close(nm_sock);
        return;
    }
    
    char ss_ip[INET_ADDRSTRLEN];
    int ss_port;
    strcpy(ss_ip, resp.ss_ip);
    ss_port = resp.ss_port;
    close(nm_sock);
    
    // Connect to SS
    int ss_sock = connect_to_ss(ss_ip, ss_port);
    if (ss_sock < 0) {
        printf("Failed to connect to storage server\n");
        return;
    }
    
    req.op_code = OP_EXEC;
    send_request(ss_sock, &req);
    recv_response(ss_sock, &resp);
    
    if (resp.status == SUCCESS) {
        printf("%s", resp.message);
    } else {
        printf("Error: %s\n", resp.message);
    }
    
    close(ss_sock);
}

void print_help() {
    printf("\nAvailable Commands:\n");
    printf("  VIEW                  - List files accessible to you\n");
    printf("  VIEW -a               - List all files on the system\n");
    printf("  VIEW -l               - List files with details\n");
    printf("  VIEW -al              - List all files with details\n");
    printf("  READ <filename>       - Display file content\n");
    printf("  CREATE <filename>     - Create a new empty file\n");
    printf("  WRITE <file> <s> <w> <content> - Update sentence s, word w\n");
    printf("  DELETE <filename>     - Delete a file (owner only)\n");
    printf("  INFO <filename>       - Display file metadata\n");
    printf("  STREAM <filename>     - Stream file word-by-word\n");
    printf("  UNDO <filename>       - Revert last change\n");
    printf("  LIST                  - List all registered users\n");
    printf("  ADDACCESS -R <file> <user>  - Grant read access\n");
    printf("  ADDACCESS -W <file> <user>  - Grant write access\n");
    printf("  REMACCESS <file> <user>     - Remove access\n");
    printf("  EXEC <filename>       - Execute file as shell script\n");
    printf("  help                  - Show this help message\n");
    printf("  exit/quit             - Exit the client\n\n");
}
