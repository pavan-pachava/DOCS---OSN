#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <errno.h>
#include <time.h>
#include <sys/time.h>
#include <signal.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>

// Configuration constants
#define MAX_BUFFER_SIZE 65536
#define MAX_FILENAME_LEN 512
#define MAX_USERNAME_LEN 64
#define MAX_SENTENCE_LEN 2048
#define MAX_PATH_LEN 1024
#define MAX_CLIENTS 100
#define MAX_STORAGE_SERVERS 50
#define MAX_FILES_PER_SERVER 10000
#define STREAM_DELAY_MS 100

// Error codes
#define SUCCESS 0
#define ERR_FILE_NOT_FOUND -1
#define ERR_UNAUTHORIZED -2
#define ERR_FILE_LOCKED -3
#define ERR_INVALID_INDEX -4
#define ERR_FILE_EXISTS -5
#define ERR_SENTENCE_NOT_FOUND -6
#define ERR_STORAGE_SERVER_DOWN -7
#define ERR_NAME_SERVER_DOWN -8
#define ERR_PERMISSION_DENIED -9
#define ERR_INVALID_COMMAND -10
#define ERR_CONNECTION_FAILED -11
#define ERR_SERVER_FULL -12

// Operation codes
#define OP_REGISTER_SS 100
#define OP_REGISTER_CLIENT 101
#define OP_CREATE 200
#define OP_DELETE 201
#define OP_READ 202
#define OP_WRITE 203
#define OP_STREAM 204
#define OP_INFO 205
#define OP_VIEW 206
#define OP_UNDO 207
#define OP_LIST_USERS 208
#define OP_ADD_ACCESS 209
#define OP_REM_ACCESS 210
#define OP_EXEC 211
#define OP_STOP 212
#define OP_ACK 213
#define OP_ETIIRM 214

// Access control
#define ACCESS_NONE 0
#define ACCESS_READ 1
#define ACCESS_WRITE 2

// File metadata structure
typedef struct {
    char filename[MAX_FILENAME_LEN];
    char owner[MAX_USERNAME_LEN];
    int word_count;
    int char_count;
    time_t created;
    time_t last_modified;
    time_t last_accessed;
    int size_bytes;
    int ss_id; // Storage server ID
    int access_list[MAX_CLIENTS]; // Access permissions indexed by user ID
} FileMetadata;

// Storage server info
typedef struct {
    int ss_id;
    char ip[INET_ADDRSTRLEN];
    int nm_port;
    int client_port;
    int is_active;
    int file_count;
    char files[MAX_FILES_PER_SERVER][MAX_FILENAME_LEN];
    pthread_mutex_t lock;
} StorageServerInfo;

// Client info
typedef struct {
    int client_id;
    char username[MAX_USERNAME_LEN];
    char ip[INET_ADDRSTRLEN];
    int port;
    int is_active;
} ClientInfo;

// Request/Response structures
typedef struct {
    int op_code;
    char username[MAX_USERNAME_LEN];
    char filename[MAX_FILENAME_LEN];
    int sentence_index;
    int word_index;
    char data[MAX_BUFFER_SIZE];
    int data_len;
    int client_id;
    int ss_id;
} Request;

typedef struct {
    int status;
    char message[MAX_BUFFER_SIZE];
    char ss_ip[INET_ADDRSTRLEN];
    int ss_port;
    int data_len;
    FileMetadata metadata;
} Response;

// Sentence structure for file content
typedef struct {
    char content[MAX_SENTENCE_LEN];
    int word_count;
    int char_count;
    int is_locked;
    char locked_by[MAX_USERNAME_LEN];
} Sentence;

// Undo stack entry
typedef struct {
    char content[MAX_BUFFER_SIZE];
    time_t timestamp;
} UndoEntry;

// Logging
void log_message(const char* component, const char* format, ...);
void log_request(const char* component, Request* req);
void log_response(const char* component, Response* resp);

// Utility functions
char* get_timestamp();
int send_request(int sockfd, Request* req);
int recv_request(int sockfd, Request* req);
int send_response(int sockfd, Response* resp);
int recv_response(int sockfd, Response* resp);
const char* get_error_message(int error_code);
int is_sentence_delimiter(char c);
int parse_sentences(char* content, Sentence* sentences, int max_sentences);
void serialize_file_metadata(FileMetadata* meta, char* buffer);
void deserialize_file_metadata(char* buffer, FileMetadata* meta);

#endif // COMMON_H
