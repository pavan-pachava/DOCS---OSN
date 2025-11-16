#include "common.h"
#include <sys/stat.h>
#include <dirent.h>

#ifndef SS_MAX_FILES
#define SS_MAX_FILES 200
#endif

// Global data
char storage_path[MAX_PATH_LEN] = "./storage/";
int ss_id = -1;
char nm_ip[INET_ADDRSTRLEN];
int nm_port;
int client_port;

typedef struct {
    char filename[MAX_FILENAME_LEN];
    Sentence sentences[1000];
    int sentence_count;
    UndoEntry undo_stack;
    pthread_mutex_t file_lock;
} FileData;

FileData *file_storage = NULL;
int file_storage_count = 0;
pthread_mutex_t storage_lock = PTHREAD_MUTEX_INITIALIZER;

// Function declarations
void register_with_name_server();
void* handle_client_request(void* arg);
void handle_create(int sockfd, Request* req);
void handle_read(int sockfd, Request* req);
void handle_write(int sockfd, Request* req);
void handle_delete(int sockfd, Request* req);
void handle_stream(int sockfd, Request* req);
void handle_undo(int sockfd, Request* req);
void handle_exec(int sockfd, Request* req);
int load_file_from_disk(const char* filename, FileData* file_data);
int save_file_to_disk(const char* filename, FileData* file_data);
int find_file_in_storage(const char* filename);

int main(int argc, char* argv[]) {
    if (argc != 4) {
        fprintf(stderr, "Usage: %s <nm_ip> <nm_port> <client_port>\n", argv[0]);
        exit(1);
    }
    
    strcpy(nm_ip, argv[1]);
    nm_port = atoi(argv[2]);
    client_port = atoi(argv[3]);
    
    log_message("SS", "Storage Server starting...");
    
    // Create storage directory
    mkdir(storage_path, 0755);
    
    // Initialize file storage (allocate on heap to avoid huge .bss)
    file_storage = calloc(SS_MAX_FILES, sizeof(FileData));
    if (file_storage == NULL) {
        perror("Failed to allocate file storage");
        exit(1);
    }
    for (int i = 0; i < SS_MAX_FILES; i++) {
        pthread_mutex_init(&file_storage[i].file_lock, NULL);
    }
    
    // Register with Name Server
    register_with_name_server();
    
    // Start client listener
    int server_fd, client_sock;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("Socket creation failed");
        exit(1);
    }
    
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(client_port);
    
    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed");
        exit(1);
    }
    
    if (listen(server_fd, 50) < 0) {
        perror("Listen failed");
        exit(1);
    }
    
    log_message("SS", "Storage Server ready on port %d", client_port);
    
    while (1) {
        client_sock = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
        if (client_sock < 0) {
            continue;
        }
        
        pthread_t thread;
        int* sock_ptr = malloc(sizeof(int));
        *sock_ptr = client_sock;
        
        if (pthread_create(&thread, NULL, handle_client_request, sock_ptr) != 0) {
            close(client_sock);
            free(sock_ptr);
        } else {
            pthread_detach(thread);
        }
    }
    
    close(server_fd);
    return 0;
}

void register_with_name_server() {
    int sockfd;
    struct sockaddr_in nm_addr;
    
    if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        log_message("SS", "Failed to create socket for NM registration");
        exit(1);
    }
    
    memset(&nm_addr, 0, sizeof(nm_addr));
    nm_addr.sin_family = AF_INET;
    nm_addr.sin_port = htons(nm_port);
    inet_pton(AF_INET, nm_ip, &nm_addr.sin_addr);
    
    // Retry connection up to 5 times with 500ms delay
    int retries = 5;
    while (connect(sockfd, (struct sockaddr*)&nm_addr, sizeof(nm_addr)) < 0) {
        if (--retries == 0) {
            log_message("SS", "Failed to connect to Name Server after retries");
            exit(1);
        }
        close(sockfd);
        log_message("SS", "Name Server not ready, retrying... (%d attempts left)", retries);
        usleep(500000);
        if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
            log_message("SS", "Failed to create socket for NM registration");
            exit(1);
        }
    }
    
    Request req = {0};
    req.op_code = OP_REGISTER_SS;
    req.data_len = nm_port;
    req.sentence_index = client_port;
    strcpy(req.data, "127.0.0.1");
    
    send_request(sockfd, &req);
    
    Response resp;
    recv_response(sockfd, &resp);
    
    if (resp.status == SUCCESS) {
        log_message("SS", "Registered with Name Server: %s", resp.message);
    } else {
        log_message("SS", "Registration failed: %s", resp.message);
        exit(1);
    }
    
    close(sockfd);
}

void* handle_client_request(void* arg) {
    int sockfd = *(int*)arg;
    free(arg);
    
    Request req;
    if (recv_request(sockfd, &req) < 0) {
        close(sockfd);
        return NULL;
    }
    
    log_request("SS", &req);
    
    switch (req.op_code) {
        case OP_CREATE:
            handle_create(sockfd, &req);
            break;
        case OP_READ:
            handle_read(sockfd, &req);
            break;
        case OP_WRITE:
            handle_write(sockfd, &req);
            break;
        case OP_DELETE:
            handle_delete(sockfd, &req);
            break;
        case OP_STREAM:
            handle_stream(sockfd, &req);
            break;
        case OP_UNDO:
            handle_undo(sockfd, &req);
            break;
        case OP_EXEC:
            handle_exec(sockfd, &req);
            break;
        default:
            Response resp = {0};
            resp.status = ERR_INVALID_COMMAND;
            strcpy(resp.message, "Unknown operation");
            send_response(sockfd, &resp);
    }
    
    close(sockfd);
    return NULL;
}

void handle_create(int sockfd, Request* req) {
    Response resp = {0};
    
    pthread_mutex_lock(&storage_lock);
    
    if (file_storage_count >= SS_MAX_FILES) {
        resp.status = ERR_SERVER_FULL;
        strcpy(resp.message, "Storage server full");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&storage_lock);
        return;
    }
    
    // Check if already exists
    if (find_file_in_storage(req->filename) != -1) {
        resp.status = ERR_FILE_EXISTS;
        strcpy(resp.message, "File already exists");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&storage_lock);
        return;
    }
    
    // Create new file entry
    FileData* file = &file_storage[file_storage_count];
    strcpy(file->filename, req->filename);
    file->sentence_count = 0;
    memset(file->sentences, 0, sizeof(file->sentences));
    file_storage_count++;
    
    // Save empty file to disk
    save_file_to_disk(req->filename, file);
    
    resp.status = SUCCESS;
    strcpy(resp.message, "File Created Successfully!");
    
    log_message("SS", "File created: %s", req->filename);
    
    pthread_mutex_unlock(&storage_lock);
    
    send_response(sockfd, &resp);
}

void handle_read(int sockfd, Request* req) {
    Response resp = {0};
    
    pthread_mutex_lock(&storage_lock);
    
    int file_idx = find_file_in_storage(req->filename);
    if (file_idx == -1) {
        resp.status = ERR_FILE_NOT_FOUND;
        strcpy(resp.message, "File not found");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&storage_lock);
        return;
    }
    
    FileData* file = &file_storage[file_idx];
    
    pthread_mutex_lock(&file->file_lock);
    
    // Load from disk if needed
    if (file->sentence_count == 0) {
        load_file_from_disk(req->filename, file);
    }
    
    // Reconstruct full content
    char content[MAX_BUFFER_SIZE] = "";
    for (int i = 0; i < file->sentence_count; i++) {
        strcat(content, file->sentences[i].content);
        if (i < file->sentence_count - 1) {
            strcat(content, " ");
        }
    }
    
    resp.status = SUCCESS;
    strcpy(resp.message, content);
    
    pthread_mutex_unlock(&file->file_lock);
    pthread_mutex_unlock(&storage_lock);
    
    send_response(sockfd, &resp);
}

void handle_write(int sockfd, Request* req) {
    Response resp = {0};
    
    pthread_mutex_lock(&storage_lock);
    
    int file_idx = find_file_in_storage(req->filename);
    if (file_idx == -1) {
        resp.status = ERR_FILE_NOT_FOUND;
        strcpy(resp.message, "File not found");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&storage_lock);
        return;
    }
    
    FileData* file = &file_storage[file_idx];
    
    pthread_mutex_lock(&file->file_lock);
    
    // Load from disk if needed
    if (file->sentence_count == 0) {
        load_file_from_disk(req->filename, file);
    }
    
    int sent_idx = req->sentence_index;
    int word_idx = req->word_index;
    
    // Validate indices
    if (sent_idx < 0 || sent_idx >= file->sentence_count) {
        resp.status = ERR_INVALID_INDEX;
        strcpy(resp.message, "ERROR: Sentence index out of range.");
        pthread_mutex_unlock(&file->file_lock);
        pthread_mutex_unlock(&storage_lock);
        send_response(sockfd, &resp);
        return;
    }
    
    Sentence* sentence = &file->sentences[sent_idx];
    
    // Check if locked
    if (sentence->is_locked && strcmp(sentence->locked_by, req->username) != 0) {
        resp.status = ERR_FILE_LOCKED;
        strcpy(resp.message, "Sentence is locked by another user");
        pthread_mutex_unlock(&file->file_lock);
        pthread_mutex_unlock(&storage_lock);
        send_response(sockfd, &resp);
        return;
    }
    
    // Lock sentence
    sentence->is_locked = 1;
    strcpy(sentence->locked_by, req->username);
    
    // Save undo info
    strcpy(file->undo_stack.content, sentence->content);
    file->undo_stack.timestamp = time(NULL);
    
    // Update sentence
    char* words[256];
    int word_count = 0;
    char temp[MAX_SENTENCE_LEN];
    strcpy(temp, sentence->content);
    
    char* token = strtok(temp, " ");
    while (token != NULL && word_count < 256) {
        words[word_count++] = strdup(token);
        token = strtok(NULL, " ");
    }
    
    // Validate word index
    if (word_idx < 0 || word_idx >= word_count) {
        resp.status = ERR_INVALID_INDEX;
        strcpy(resp.message, "ERROR: Word index out of range.");
        
        for (int i = 0; i < word_count; i++) free(words[i]);
        
        pthread_mutex_unlock(&file->file_lock);
        pthread_mutex_unlock(&storage_lock);
        send_response(sockfd, &resp);
        return;
    }
    
    // Replace word
    free(words[word_idx]);
    words[word_idx] = strdup(req->data);
    
    // Reconstruct sentence
    memset(sentence->content, 0, sizeof(sentence->content));
    for (int i = 0; i < word_count; i++) {
        strcat(sentence->content, words[i]);
        if (i < word_count - 1) strcat(sentence->content, " ");
        free(words[i]);
    }
    
    // Save to disk
    save_file_to_disk(req->filename, file);
    
    // Send ETIIRM response first
    resp.status = SUCCESS;
    strcpy(resp.message, "Write Successful!");
    send_response(sockfd, &resp);
    
    // Wait for ETIIRM acknowledgment
    Request etiirm_req;
    if (recv_request(sockfd, &etiirm_req) == 0 && etiirm_req.op_code == OP_ETIIRM) {
        // Unlock sentence
        sentence->is_locked = 0;
        memset(sentence->locked_by, 0, sizeof(sentence->locked_by));
        log_message("SS", "Sentence unlocked after ETIIRM");
    }
    
    pthread_mutex_unlock(&file->file_lock);
    pthread_mutex_unlock(&storage_lock);
}

void handle_delete(int sockfd, Request* req) {
    Response resp = {0};
    
    pthread_mutex_lock(&storage_lock);
    
    int file_idx = find_file_in_storage(req->filename);
    if (file_idx == -1) {
        resp.status = ERR_FILE_NOT_FOUND;
        strcpy(resp.message, "File not found");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&storage_lock);
        return;
    }
    
    // Delete from disk
    char filepath[MAX_PATH_LEN];
    sprintf(filepath, "%s%s", storage_path, req->filename);
    unlink(filepath);
    
    // Remove from storage
    for (int i = file_idx; i < file_storage_count - 1; i++) {
        file_storage[i] = file_storage[i + 1];
    }
    file_storage_count--;
    
    resp.status = SUCCESS;
    sprintf(resp.message, "File '%s' deleted successfully!", req->filename);
    
    log_message("SS", "File deleted: %s", req->filename);
    
    pthread_mutex_unlock(&storage_lock);
    
    send_response(sockfd, &resp);
}

void handle_stream(int sockfd, Request* req) {
    Response resp = {0};
    
    pthread_mutex_lock(&storage_lock);
    
    int file_idx = find_file_in_storage(req->filename);
    if (file_idx == -1) {
        resp.status = ERR_FILE_NOT_FOUND;
        strcpy(resp.message, "File not found");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&storage_lock);
        return;
    }
    
    FileData* file = &file_storage[file_idx];
    
    pthread_mutex_lock(&file->file_lock);
    
    if (file->sentence_count == 0) {
        load_file_from_disk(req->filename, file);
    }
    
    // Stream word by word
    for (int i = 0; i < file->sentence_count; i++) {
        char temp[MAX_SENTENCE_LEN];
        strcpy(temp, file->sentences[i].content);
        
        char* word = strtok(temp, " ");
        while (word != NULL) {
            memset(&resp, 0, sizeof(resp));
            resp.status = SUCCESS;
            strcpy(resp.message, word);
            send_response(sockfd, &resp);
            
            usleep(STREAM_DELAY_MS * 1000);
            word = strtok(NULL, " ");
        }
    }
    
    // Send STOP signal
    resp.status = SUCCESS;
    strcpy(resp.message, "STOP");
    send_response(sockfd, &resp);
    
    pthread_mutex_unlock(&file->file_lock);
    pthread_mutex_unlock(&storage_lock);
}

void handle_undo(int sockfd, Request* req) {
    Response resp = {0};
    
    pthread_mutex_lock(&storage_lock);
    
    int file_idx = find_file_in_storage(req->filename);
    if (file_idx == -1) {
        resp.status = ERR_FILE_NOT_FOUND;
        strcpy(resp.message, "File not found");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&storage_lock);
        return;
    }
    
    FileData* file = &file_storage[file_idx];
    
    pthread_mutex_lock(&file->file_lock);
    
    // Check if undo available
    if (strlen(file->undo_stack.content) == 0) {
        resp.status = ERR_INVALID_COMMAND;
        strcpy(resp.message, "No undo history available");
        pthread_mutex_unlock(&file->file_lock);
        pthread_mutex_unlock(&storage_lock);
        send_response(sockfd, &resp);
        return;
    }
    
    // Find last modified sentence (simple approach - undo last sentence)
    if (file->sentence_count > 0) {
        strcpy(file->sentences[file->sentence_count - 1].content, file->undo_stack.content);
        memset(file->undo_stack.content, 0, sizeof(file->undo_stack.content));
        
        save_file_to_disk(req->filename, file);
        
        resp.status = SUCCESS;
        strcpy(resp.message, "Undo Successful!");
    }
    
    pthread_mutex_unlock(&file->file_lock);
    pthread_mutex_unlock(&storage_lock);
    
    send_response(sockfd, &resp);
}

void handle_exec(int sockfd, Request* req) {
    Response resp = {0};
    
    pthread_mutex_lock(&storage_lock);
    
    int file_idx = find_file_in_storage(req->filename);
    if (file_idx == -1) {
        resp.status = ERR_FILE_NOT_FOUND;
        strcpy(resp.message, "File not found");
        send_response(sockfd, &resp);
        pthread_mutex_unlock(&storage_lock);
        return;
    }
    
    FileData* file = &file_storage[file_idx];
    
    pthread_mutex_lock(&file->file_lock);
    
    if (file->sentence_count == 0) {
        load_file_from_disk(req->filename, file);
    }
    
    // Execute file content as shell commands
    char filepath[MAX_PATH_LEN];
    sprintf(filepath, "%s%s", storage_path, req->filename);
    
    FILE* fp = popen(filepath, "r");
    if (fp == NULL) {
        resp.status = ERR_INVALID_COMMAND;
        strcpy(resp.message, "Execution failed");
    } else {
        char output[MAX_BUFFER_SIZE] = "";
        char line[1024];
        while (fgets(line, sizeof(line), fp) != NULL) {
            strcat(output, line);
        }
        pclose(fp);
        
        resp.status = SUCCESS;
        strcpy(resp.message, output);
    }
    
    pthread_mutex_unlock(&file->file_lock);
    pthread_mutex_unlock(&storage_lock);
    
    send_response(sockfd, &resp);
}

int find_file_in_storage(const char* filename) {
    for (int i = 0; i < file_storage_count; i++) {
        if (strcmp(file_storage[i].filename, filename) == 0) {
            return i;
        }
    }
    return -1;
}

int load_file_from_disk(const char* filename, FileData* file_data) {
    char filepath[MAX_PATH_LEN];
    sprintf(filepath, "%s%s", storage_path, filename);
    
    FILE* fp = fopen(filepath, "r");
    if (fp == NULL) {
        return -1;
    }
    
    char content[MAX_BUFFER_SIZE] = "";
    char line[2048];
    while (fgets(line, sizeof(line), fp) != NULL) {
        strcat(content, line);
    }
    fclose(fp);
    
    // Parse into sentences
    file_data->sentence_count = parse_sentences(content, file_data->sentences, 1000);
    
    return 0;
}

int save_file_to_disk(const char* filename, FileData* file_data) {
    char filepath[MAX_PATH_LEN];
    sprintf(filepath, "%s%s", storage_path, filename);
    
    FILE* fp = fopen(filepath, "w");
    if (fp == NULL) {
        return -1;
    }
    
    for (int i = 0; i < file_data->sentence_count; i++) {
        fprintf(fp, "%s", file_data->sentences[i].content);
        if (i < file_data->sentence_count - 1) {
            fprintf(fp, " ");
        }
    }
    
    fclose(fp);
    return 0;
}
