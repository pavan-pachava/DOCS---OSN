#include "common.h"
#include <sys/select.h>

// Global data structures
StorageServerInfo storage_servers[MAX_STORAGE_SERVERS];
ClientInfo clients[MAX_CLIENTS];
FileMetadata files[MAX_FILES_PER_SERVER * MAX_STORAGE_SERVERS];
int ss_count = 0;
int client_count = 0;
int file_count = 0;

pthread_mutex_t ss_lock = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t client_lock = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t file_lock = PTHREAD_MUTEX_INITIALIZER;

// LRU Cache for efficient search
typedef struct {
    char filename[MAX_FILENAME_LEN];
    int file_index;
    time_t access_time;
} CacheEntry;

#define CACHE_SIZE 100
CacheEntry cache[CACHE_SIZE];
int cache_count = 0;
pthread_mutex_t cache_lock = PTHREAD_MUTEX_INITIALIZER;

// Function declarations
int find_file(const char* filename);
int find_client_by_username(const char* username);
int find_storage_server(int ss_id);
void* handle_client_connection(void* arg);
void* handle_ss_connection(void* arg);
void register_storage_server(int sockfd, Request* req);
void register_client(int sockfd, Request* req);
void handle_view_request(int sockfd, Request* req);
void handle_forward_request(int sockfd, Request* req);
void handle_create_request(int sockfd, Request* req);
void handle_delete_request(int sockfd, Request* req);
void handle_info_request(int sockfd, Request* req);
void handle_list_users(int sockfd, Request* req);
void handle_access_control(int sockfd, Request* req);
void update_cache(const char* filename, int file_index);
int search_cache(const char* filename);

// Main function
int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        exit(1);
    }
    
    int port = atoi(argv[1]);
    int server_fd, client_sock;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    
    log_message("NM", "Name Server starting on port %d", port);
    
    // Initialize storage
    memset(storage_servers, 0, sizeof(storage_servers));
    memset(clients, 0, sizeof(clients));
    memset(files, 0, sizeof(files));
    memset(cache, 0, sizeof(cache));
    
    // Create socket
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("Socket creation failed");
        exit(1);
    }
    
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    // Bind
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);
    
    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed");
        exit(1);
    }
    
    // Listen
    if (listen(server_fd, 50) < 0) {
        perror("Listen failed");
        exit(1);
    }
    
    log_message("NM", "Name Server ready and listening...");
    
    // Accept connections
    while (1) {
        client_sock = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
        if (client_sock < 0) {
            log_message("NM", "Accept failed: %s", strerror(errno));
            continue;
        }
        
        pthread_t thread;
        int* sock_ptr = malloc(sizeof(int));
        *sock_ptr = client_sock;
        
        if (pthread_create(&thread, NULL, handle_client_connection, sock_ptr) != 0) {
            log_message("NM", "Thread creation failed");
            close(client_sock);
            free(sock_ptr);
        } else {
            pthread_detach(thread);
        }
    }
    
    close(server_fd);
    return 0;
}

// Handle incoming connections
void* handle_client_connection(void* arg) {
    int sockfd = *(int*)arg;
    free(arg);
    
    Request req;
    memset(&req, 0, sizeof(req));
    
    if (recv_request(sockfd, &req) < 0) {
        close(sockfd);
        return NULL;
    }
    
    log_request("NM", &req);
    
    switch (req.op_code) {
        case OP_REGISTER_SS:
            register_storage_server(sockfd, &req);
            break;
        case OP_REGISTER_CLIENT:
            register_client(sockfd, &req);
            break;
        case OP_VIEW:
            handle_view_request(sockfd, &req);
            break;
        case OP_CREATE:
            handle_create_request(sockfd, &req);
            break;
        case OP_DELETE:
            handle_delete_request(sockfd, &req);
            break;
        case OP_INFO:
            handle_info_request(sockfd, &req);
            break;
        case OP_LIST_USERS:
            handle_list_users(sockfd, &req);
            break;
        case OP_ADD_ACCESS:
        case OP_REM_ACCESS:
            handle_access_control(sockfd, &req);
            break;
        case OP_READ:
        case OP_WRITE:
        case OP_STREAM:
        case OP_UNDO:
        case OP_EXEC:
            // Return storage server info so client can connect directly
            handle_forward_request(sockfd, &req);
            break;
        default:
            log_message("NM", "Unknown operation: %d", req.op_code);
            Response resp = {0};
            resp.status = ERR_INVALID_COMMAND;
            strcpy(resp.message, "Invalid operation");
            send_response(sockfd, &resp);
    }
    
    close(sockfd);
    return NULL;
}

// Register storage server
void register_storage_server(int sockfd, Request* req) {
    pthread_mutex_lock(&ss_lock);
    
    if (ss_count >= MAX_STORAGE_SERVERS) {
        Response resp = {0};
        resp.status = ERR_SERVER_FULL;
        strcpy(resp.message, "Maximum storage servers reached");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&ss_lock);
        return;
    }
    
    StorageServerInfo* ss = &storage_servers[ss_count];
    ss->ss_id = ss_count;
    ss->nm_port = req->data_len; // Port sent in data_len
    ss->client_port = req->sentence_index; // Client port in sentence_index
    strcpy(ss->ip, req->data);
    ss->is_active = 1;
    ss->file_count = 0;
    pthread_mutex_init(&ss->lock, NULL);
    
    ss_count++;
    
    Response resp = {0};
    resp.status = SUCCESS;
    sprintf(resp.message, "Storage Server registered with ID: %d", ss->ss_id);
    send_response(sockfd, &resp);
    
    log_message("NM", "Storage Server %d registered: %s:%d", ss->ss_id, ss->ip, ss->nm_port);
    
    pthread_mutex_unlock(&ss_lock);
}

// Register client
void register_client(int sockfd, Request* req) {
    pthread_mutex_lock(&client_lock);
    
    int client_id = find_client_by_username(req->username);
    
    if (client_id == -1) {
        if (client_count >= MAX_CLIENTS) {
            Response resp = {0};
            resp.status = ERR_SERVER_FULL;
            strcpy(resp.message, "Maximum clients reached");
            send_response(sockfd, &resp);
            pthread_mutex_unlock(&client_lock);
            return;
        }
        
        client_id = client_count;
        ClientInfo* client = &clients[client_id];
        client->client_id = client_id;
        strcpy(client->username, req->username);
        client->is_active = 1;
        client_count++;
    } else {
        clients[client_id].is_active = 1;
    }
    
    Response resp = {0};
    resp.status = SUCCESS;
    sprintf(resp.message, "Client registered with ID: %d", client_id);
    send_response(sockfd, &resp);
    
    log_message("NM", "Client registered: %s (ID: %d)", req->username, client_id);
    
    pthread_mutex_unlock(&client_lock);
}

// Handle VIEW request
void handle_view_request(int sockfd, Request* req) {
    Response resp = {0};
    
    // Check flags in filename
    int show_all = (strstr(req->filename, "-a") != NULL);
    int show_details = (strstr(req->filename, "-l") != NULL);
    
    pthread_mutex_lock(&file_lock);
    
    char result[MAX_BUFFER_SIZE] = "";
    int client_id = find_client_by_username(req->username);
    
    if (show_details) {
        strcat(result, "--------------------------------------------------------\n");
        strcat(result, "| Filename | Words | Chars | Last Access Time | Owner |\n");
        strcat(result, "|-----------+-------+-------+------------------+-------|\n");
    }
    
    for (int i = 0; i < file_count; i++) {
        FileMetadata* file = &files[i];
        
        // Check access rights
        int has_access = 0;
        if (strcmp(file->owner, req->username) == 0) {
            has_access = 1;
        } else if (client_id != -1 && file->access_list[client_id] > ACCESS_NONE) {
            has_access = 1;
        }
        
        if (!show_all && !has_access) continue;
        
        if (show_details) {
            char line[512];
            char time_str[64];
            strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M", localtime(&file->last_accessed));
            sprintf(line, "| %-9s | %5d | %5d | %16s | %5s |\n",
                    file->filename, file->word_count, file->char_count, time_str, file->owner);
            strcat(result, line);
        } else {
            strcat(result, "--> ");
            strcat(result, file->filename);
            strcat(result, "\n");
        }
    }
    
    if (show_details) {
        strcat(result, "--------------------------------------------------------\n");
    }
    
    resp.status = SUCCESS;
    strcpy(resp.message, result);
    
    pthread_mutex_unlock(&file_lock);
    
    send_response(sockfd, &resp);
}

// Find file by name
int find_file(const char* filename) {
    // Check cache first
    int cached = search_cache(filename);
    if (cached != -1) return cached;
    
    // Linear search with caching
    for (int i = 0; i < file_count; i++) {
        if (strcmp(files[i].filename, filename) == 0) {
            update_cache(filename, i);
            return i;
        }
    }
    return -1;
}

// Find client by username
int find_client_by_username(const char* username) {
    for (int i = 0; i < client_count; i++) {
        if (strcmp(clients[i].username, username) == 0) {
            return i;
        }
    }
    return -1;
}

// Find storage server
int find_storage_server(int ss_id) {
    if (ss_id >= 0 && ss_id < ss_count) {
        return ss_id;
    }
    return -1;
}

// LRU Cache functions
void update_cache(const char* filename, int file_index) {
    pthread_mutex_lock(&cache_lock);
    
    // Check if already in cache
    for (int i = 0; i < cache_count; i++) {
        if (strcmp(cache[i].filename, filename) == 0) {
            cache[i].access_time = time(NULL);
            pthread_mutex_unlock(&cache_lock);
            return;
        }
    }
    
    // Add new entry
    if (cache_count < CACHE_SIZE) {
        strcpy(cache[cache_count].filename, filename);
        cache[cache_count].file_index = file_index;
        cache[cache_count].access_time = time(NULL);
        cache_count++;
    } else {
        // Replace LRU entry
        int lru_idx = 0;
        time_t min_time = cache[0].access_time;
        for (int i = 1; i < CACHE_SIZE; i++) {
            if (cache[i].access_time < min_time) {
                min_time = cache[i].access_time;
                lru_idx = i;
            }
        }
        strcpy(cache[lru_idx].filename, filename);
        cache[lru_idx].file_index = file_index;
        cache[lru_idx].access_time = time(NULL);
    }
    
    pthread_mutex_unlock(&cache_lock);
}

int search_cache(const char* filename) {
    pthread_mutex_lock(&cache_lock);
    
    for (int i = 0; i < cache_count; i++) {
        if (strcmp(cache[i].filename, filename) == 0) {
            cache[i].access_time = time(NULL);
            int idx = cache[i].file_index;
            pthread_mutex_unlock(&cache_lock);
            return idx;
        }
    }
    
    pthread_mutex_unlock(&cache_lock);
    return -1;
}

// Handle CREATE request
void handle_create_request(int sockfd, Request* req) {
    Response resp = {0};
    
    pthread_mutex_lock(&file_lock);
    
    // Check if file exists
    if (find_file(req->filename) != -1) {
        resp.status = ERR_FILE_EXISTS;
        strcpy(resp.message, "File already exists");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&file_lock);
        return;
    }
    
    // Check if any storage servers are available
    if (ss_count == 0) {
        resp.status = ERR_STORAGE_SERVER_DOWN;
        strcpy(resp.message, "No storage servers available");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&file_lock);
        return;
    }
    
    // Select storage server (round-robin)
    int ss_id = file_count % ss_count;
    
    // Add to file list
    FileMetadata* file = &files[file_count];
    strcpy(file->filename, req->filename);
    strcpy(file->owner, req->username);
    file->created = time(NULL);
    file->last_modified = time(NULL);
    file->last_accessed = time(NULL);
    file->ss_id = ss_id;
    file->word_count = 0;
    file->char_count = 0;
    file->size_bytes = 0;
    
    int client_id = find_client_by_username(req->username);
    if (client_id != -1) {
        file->access_list[client_id] = ACCESS_WRITE;
    }
    
    file_count++;
    
    // Return SS info for client to connect
    resp.status = SUCCESS;
    strcpy(resp.ss_ip, storage_servers[ss_id].ip);
    resp.ss_port = storage_servers[ss_id].client_port;
    strcpy(resp.message, "File created successfully");
    
    log_message("NM", "File created: %s by %s on SS %d", req->filename, req->username, ss_id);
    
    pthread_mutex_unlock(&file_lock);
    
    send_response(sockfd, &resp);
}

// Handle DELETE request
void handle_delete_request(int sockfd, Request* req) {
    Response resp = {0};
    
    pthread_mutex_lock(&file_lock);
    
    int file_idx = find_file(req->filename);
    if (file_idx == -1) {
        resp.status = ERR_FILE_NOT_FOUND;
        strcpy(resp.message, "File not found");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&file_lock);
        return;
    }
    
    // Check ownership
    if (strcmp(files[file_idx].owner, req->username) != 0) {
        resp.status = ERR_PERMISSION_DENIED;
        strcpy(resp.message, "Only owner can delete file");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&file_lock);
        return;
    }
    
    // Get SS info
    int ss_id = files[file_idx].ss_id;
    resp.status = SUCCESS;
    strcpy(resp.ss_ip, storage_servers[ss_id].ip);
    resp.ss_port = storage_servers[ss_id].client_port;
    sprintf(resp.message, "File '%s' deleted successfully", req->filename);
    
    // Remove from list (shift array)
    for (int i = file_idx; i < file_count - 1; i++) {
        files[i] = files[i + 1];
    }
    file_count--;
    
    log_message("NM", "File deleted: %s by %s", req->filename, req->username);
    
    pthread_mutex_unlock(&file_lock);
    
    send_response(sockfd, &resp);
}

// Handle INFO request
void handle_info_request(int sockfd, Request* req) {
    Response resp = {0};
    
    pthread_mutex_lock(&file_lock);
    
    int file_idx = find_file(req->filename);
    if (file_idx == -1) {
        resp.status = ERR_FILE_NOT_FOUND;
        strcpy(resp.message, "File not found");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&file_lock);
        return;
    }
    
    FileMetadata* file = &files[file_idx];
    resp.metadata = *file;
    resp.status = SUCCESS;
    
    char info[MAX_BUFFER_SIZE];
    sprintf(info, "--> File: %s\n--> Owner: %s\n--> Created: %s",
            file->filename, file->owner, ctime(&file->created));
    sprintf(info + strlen(info), "--> Last Modified: %s", ctime(&file->last_modified));
    sprintf(info + strlen(info), "--> Size: %d bytes\n--> Access: %s (RW)",
            file->size_bytes, file->owner);
    
    strcpy(resp.message, info);
    
    pthread_mutex_unlock(&file_lock);
    
    send_response(sockfd, &resp);
}

// Handle LIST_USERS
void handle_list_users(int sockfd, Request* req) {
    Response resp = {0};
    
    pthread_mutex_lock(&client_lock);
    
    char result[MAX_BUFFER_SIZE] = "";
    for (int i = 0; i < client_count; i++) {
        strcat(result, "--> ");
        strcat(result, clients[i].username);
        strcat(result, "\n");
    }
    
    resp.status = SUCCESS;
    strcpy(resp.message, result);
    
    pthread_mutex_unlock(&client_lock);
    
    send_response(sockfd, &resp);
}

// Handle access control
void handle_access_control(int sockfd, Request* req) {
    Response resp = {0};
    
    pthread_mutex_lock(&file_lock);
    
    int file_idx = find_file(req->filename);
    if (file_idx == -1) {
        resp.status = ERR_FILE_NOT_FOUND;
        strcpy(resp.message, "File not found");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&file_lock);
        return;
    }
    
    // Check ownership
    if (strcmp(files[file_idx].owner, req->username) != 0) {
        resp.status = ERR_PERMISSION_DENIED;
        strcpy(resp.message, "Only owner can modify access");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&file_lock);
        return;
    }
    
    // Find target user
    int target_id = find_client_by_username(req->data);
    if (target_id == -1) {
        resp.status = ERR_INVALID_COMMAND;
        strcpy(resp.message, "User not found");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&file_lock);
        return;
    }
    
    if (req->op_code == OP_ADD_ACCESS) {
        int access_type = req->sentence_index; // -R or -W
        files[file_idx].access_list[target_id] = access_type;
        resp.status = SUCCESS;
        strcpy(resp.message, "Access granted successfully!");
    } else {
        files[file_idx].access_list[target_id] = ACCESS_NONE;
        resp.status = SUCCESS;
        strcpy(resp.message, "Access removed successfully!");
    }
    
    pthread_mutex_unlock(&file_lock);
    
    send_response(sockfd, &resp);
}

// For data operations (READ/WRITE/STREAM/UNDO/EXEC) return the storage server info
void handle_forward_request(int sockfd, Request* req) {
    Response resp = {0};

    pthread_mutex_lock(&file_lock);

    int file_idx = find_file(req->filename);
    if (file_idx == -1) {
        resp.status = ERR_FILE_NOT_FOUND;
        strcpy(resp.message, "File not found");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&file_lock);
        return;
    }

    int ss_id = files[file_idx].ss_id;
    if (ss_id < 0 || ss_id >= ss_count) {
        resp.status = ERR_STORAGE_SERVER_DOWN;
        strcpy(resp.message, "Storage server unavailable");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&file_lock);
        return;
    }

    resp.status = SUCCESS;
    strcpy(resp.ss_ip, storage_servers[ss_id].ip);
    resp.ss_port = storage_servers[ss_id].client_port;
    strcpy(resp.message, "OK");

    pthread_mutex_unlock(&file_lock);

    send_response(sockfd, &resp);
}
