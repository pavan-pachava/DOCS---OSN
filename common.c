#include "common.h"
#include <stdarg.h>

// Get current timestamp as string
char* get_timestamp() {
    static char buffer[64];
    time_t now = time(NULL);
    struct tm* tm_info = localtime(&now);
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", tm_info);
    return buffer;
}

// Logging functions
void log_message(const char* component, const char* format, ...) {
    va_list args;
    va_start(args, format);
    
    printf("[%s] [%s] ", get_timestamp(), component);
    vprintf(format, args);
    printf("\n");
    fflush(stdout);
    
    va_end(args);
}

void log_request(const char* component, Request* req) {
    log_message(component, "REQUEST - OpCode: %d, User: %s, File: %s, Sentence: %d, Word: %d",
                req->op_code, req->username, req->filename, req->sentence_index, req->word_index);
}

void log_response(const char* component, Response* resp) {
    log_message(component, "RESPONSE - Status: %d, Message: %s", resp->status, resp->message);
}

// Send/Receive functions
int send_request(int sockfd, Request* req) {
    int total_sent = 0;
    int bytes_left = sizeof(Request);
    char* ptr = (char*)req;
    
    while (total_sent < bytes_left) {
        int n = send(sockfd, ptr + total_sent, bytes_left - total_sent, 0);
        if (n <= 0) return -1;
        total_sent += n;
    }
    return 0;
}

int recv_request(int sockfd, Request* req) {
    int total_recv = 0;
    int bytes_left = sizeof(Request);
    char* ptr = (char*)req;
    
    while (total_recv < bytes_left) {
        int n = recv(sockfd, ptr + total_recv, bytes_left - total_recv, 0);
        if (n <= 0) return -1;
        total_recv += n;
    }
    return 0;
}

int send_response(int sockfd, Response* resp) {
    int total_sent = 0;
    int bytes_left = sizeof(Response);
    char* ptr = (char*)resp;
    
    while (total_sent < bytes_left) {
        int n = send(sockfd, ptr + total_sent, bytes_left - total_sent, 0);
        if (n <= 0) return -1;
        total_sent += n;
    }
    return 0;
}

int recv_response(int sockfd, Response* resp) {
    int total_recv = 0;
    int bytes_left = sizeof(Response);
    char* ptr = (char*)resp;
    
    while (total_recv < bytes_left) {
        int n = recv(sockfd, ptr + total_recv, bytes_left - total_recv, 0);
        if (n <= 0) return -1;
        total_recv += n;
    }
    return 0;
}

// Error message mapping
const char* get_error_message(int error_code) {
    switch (error_code) {
        case SUCCESS: return "Operation successful";
        case ERR_FILE_NOT_FOUND: return "File not found";
        case ERR_UNAUTHORIZED: return "Unauthorized access";
        case ERR_FILE_LOCKED: return "Sentence is locked by another user";
        case ERR_INVALID_INDEX: return "Invalid sentence or word index";
        case ERR_FILE_EXISTS: return "File already exists";
        case ERR_SENTENCE_NOT_FOUND: return "Sentence not found";
        case ERR_STORAGE_SERVER_DOWN: return "Storage server unavailable";
        case ERR_NAME_SERVER_DOWN: return "Name server unavailable";
        case ERR_PERMISSION_DENIED: return "Permission denied";
        case ERR_INVALID_COMMAND: return "Invalid command";
        case ERR_CONNECTION_FAILED: return "Connection failed";
        case ERR_SERVER_FULL: return "Server capacity reached";
        default: return "Unknown error";
    }
}

// Check if character is a sentence delimiter
int is_sentence_delimiter(char c) {
    return (c == '.' || c == '!' || c == '?');
}

// Parse content into sentences
int parse_sentences(char* content, Sentence* sentences, int max_sentences) {
    int sentence_count = 0;
    int char_idx = 0;
    int word_count = 0;
    int in_word = 0;
    
    memset(sentences, 0, sizeof(Sentence) * max_sentences);
    
    for (int i = 0; content[i] != '\0' && sentence_count < max_sentences; i++) {
        char c = content[i];
        
        // Count words
        if (c == ' ' || c == '\t' || c == '\n') {
            in_word = 0;
        } else {
            if (!in_word) {
                word_count++;
                in_word = 1;
            }
        }
        
        // Add character to current sentence
        sentences[sentence_count].content[char_idx++] = c;
        
        // Check for sentence delimiter
        if (is_sentence_delimiter(c)) {
            sentences[sentence_count].content[char_idx] = '\0';
            sentences[sentence_count].word_count = word_count;
            sentences[sentence_count].char_count = char_idx;
            sentences[sentence_count].is_locked = 0;
            
            sentence_count++;
            char_idx = 0;
            word_count = 0;
            in_word = 0;
            
            // Skip whitespace after delimiter
            while (content[i+1] == ' ') i++;
        }
    }
    
    // Handle remaining content without delimiter
    if (char_idx > 0 && sentence_count < max_sentences) {
        sentences[sentence_count].content[char_idx] = '\0';
        sentences[sentence_count].word_count = word_count;
        sentences[sentence_count].char_count = char_idx;
        sentences[sentence_count].is_locked = 0;
        sentence_count++;
    }
    
    return sentence_count;
}

// Serialization helpers
void serialize_file_metadata(FileMetadata* meta, char* buffer) {
    sprintf(buffer, "File: %s\nOwner: %s\nCreated: %s",
            meta->filename, meta->owner, ctime(&meta->created));
    sprintf(buffer + strlen(buffer), "Last Modified: %s", ctime(&meta->last_modified));
    sprintf(buffer + strlen(buffer), "Size: %d bytes\nAccess: %s (RW)",
            meta->size_bytes, meta->owner);
}

void deserialize_file_metadata(char* buffer, FileMetadata* meta) {
    // Basic parsing - can be enhanced
    sscanf(buffer, "File: %s\nOwner: %s", meta->filename, meta->owner);
}
