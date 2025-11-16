# DOCS++ OSN - Distributed File System

A complete implementation of a Network File System (NFS) with a Name Server, multiple Storage Servers, and Client interface supporting concurrent file operations with sentence-level locking.

## System Architecture

The system consists of three core components:

### 1. Name Server (NM)
- Central coordinator of the entire system
- Maintains mapping between file names and storage locations
- Handles client registration and authentication
- Manages access control lists
- Implements LRU caching for efficient file lookups
- Provides metadata services (VIEW, INFO, LIST)

### 2. Storage Servers (SS)
- Responsible for physical file storage and retrieval
- Support concurrent access with sentence-level locking
- Handle READ, WRITE, STREAM, UNDO, EXEC operations
- Automatically register with Name Server on startup
- Can be dynamically added to the system

### 3. Client
- User interface for file operations
- Communicates with NM for file location/metadata
- Directly connects to SS for data operations
- Supports all file operations with interactive commands

## Key Features

✅ **Data Persistence** - All files stored persistently on Storage Servers  
✅ **Access Control** - Owner-based permissions with read/write access control  
✅ **Logging** - Comprehensive logging of all operations with timestamps  
✅ **Error Handling** - Clear error codes and messages for all failure scenarios  
✅ **Efficient Search** - LRU cache implementation for fast file lookups  
✅ **Concurrent Access** - Sentence-level locking for concurrent writes  
✅ **Streaming** - Word-by-word streaming with configurable delay  
✅ **Undo Support** - Single-level undo per file  
✅ **Executable Files** - Execute file contents as shell commands  

## Requirements Met

### User Functionalities
- [x] View files (with flags: -a, -l, -al)
- [x] Read file content
- [x] Create new files
- [x] Write to files (sentence and word-level updates)
- [x] Undo changes
- [x] Get file information (metadata)
- [x] Delete files
- [x] Stream content word-by-word
- [x] List users
- [x] Access control (add/remove permissions)
- [x] Executable files

### System Requirements
- [x] Data persistence across server restarts
- [x] Access control enforcement
- [x] Comprehensive logging (NM and SS)
- [x] Clear error handling with error codes
- [x] Efficient search with caching (LRU)

### Specifications
- [x] NM initialization and registration
- [x] SS dynamic registration
- [x] Client registration with username
- [x] Efficient data structures (cache, hashmaps)
- [x] Client task feedback
- [x] Storage server commands from NM
- [x] Direct client-SS connection for data ops

## Building the System

### Prerequisites
- GCC compiler with pthread support
- Linux/Unix environment
- TCP socket support

### Compilation
```bash
make all
```

This will create three executables:
- `name_server` - The Name Server
- `storage_server` - The Storage Server
- `client` - The Client application

### Clean Build
```bash
make clean
```

## Running the System

### Step 1: Start the Name Server
```bash
./name_server 8080
```
The Name Server will listen on port 8080.

### Step 2: Start Storage Servers
You can start multiple storage servers. Each needs:
- NM IP address
- NM port
- Client port (unique for each SS)

```bash
# Storage Server 1
./storage_server 127.0.0.1 8080 9001

# Storage Server 2
./storage_server 127.0.0.1 8080 9002

# Storage Server 3
./storage_server 127.0.0.1 8080 9003
```

### Step 3: Start Clients
Multiple clients can connect simultaneously:

```bash
./client 127.0.0.1 8080
```

When prompted, enter a username (e.g., user1, user2, kaevi).

## Usage Examples

### Example 1: View Files
```
Client: VIEW
--> wowee.txt
--> nuh_uh.txt

Client: VIEW -a
--> wowee.txt
--> nuh_uh.txt
--> grades.txt

Client: VIEW -l
--------------------------------------------------------
| Filename | Words | Chars | Last Access Time | Owner |
|-----------+-------+-------+------------------+-------|
| wowee.txt |    69 |   420 | 2025-10-10 14:32 | user1 |
| nuh_uh.txt|    37 |   123 | 2025-10-10 14:32 | user1 |
--------------------------------------------------------
```

### Example 2: Create and Write to File
```
Client: CREATE mouse.txt
File Created Successfully!

Client: WRITE mouse.txt 0 0 Im
Write Successful!
Client: ETIIRM

Client: WRITE mouse.txt 0 1 just
Write Successful!
Client: ETIIRM

Client: READ mouse.txt
Im just a mouse.
```

### Example 3: Access Control
```
Client: INFO nuh_uh.txt
--> File: nuh_uh.txt
--> Owner: user1
--> Created: 2025-10-10 14:21
--> Last Modified: 2025-10-10 14:32
--> Size: 52 bytes
--> Access: user1 (RW)

Client: ADDACCESS -R nuh_uh.txt user2
Access granted successfully!

Client: INFO nuh_uh.txt
--> Access: user1 (RW), user2 (R)
```

### Example 4: Stream Content
```
Client: STREAM wowee.txt
OSN assignments are so fun ! I love doing them . Wish we had more of them .
```
(Words appear with 0.1 second delay between each)

### Example 5: Execute File
```
Client: EXEC LMAAO.txt
Running diagnostics...
--> LMAAO.txt
--> ROFL.txt
--> AUG.txt
Done!
```

## Architecture Details

### Communication Flow

1. **Client Registration**:
   - Client → NM: Register with username
   - NM → Client: Confirmation with client ID

2. **File Creation**:
   - Client → NM: CREATE request
   - NM: Selects SS (round-robin), updates metadata
   - NM → Client: SS IP and port
   - Client → SS: CREATE request
   - SS → Client: Confirmation

3. **Reading Files**:
   - Client → NM: Get file location
   - NM → Client: SS IP and port
   - Client → SS: READ request
   - SS → Client: File content

4. **Writing Files**:
   - Client → NM: Get file location
   - NM → Client: SS IP and port
   - Client → SS: WRITE request (locks sentence)
   - SS → Client: Write confirmation
   - Client → SS: ETIIRM (unlock)

### Data Structures

**Name Server**:
- `StorageServerInfo[]` - Array of registered storage servers
- `ClientInfo[]` - Array of registered clients
- `FileMetadata[]` - Metadata for all files in system
- `CacheEntry[]` - LRU cache for file lookups

**Storage Server**:
- `FileData[]` - In-memory file storage with sentences
- Each file has sentence array with individual locks
- Undo stack per file

### Sentence Parsing

Files are parsed into sentences based on delimiters (., !, ?):
- "Hello. How are you?" → 2 sentences
- "Wait... what?" → 2 sentences
- Delimiters work even mid-word: "Um...actually" → 2 sentences

### Concurrency Control

- **File-level mutex**: Protects file metadata arrays
- **Sentence-level locking**: Each sentence can be locked by one user
- **WRITE operation**: Locks sentence until ETIIRM received
- **Multiple readers**: Supported simultaneously
- **Concurrent writes**: Different sentences can be written concurrently

## Error Codes

| Code | Meaning |
|------|---------|
| 0 | SUCCESS |
| -1 | File not found |
| -2 | Unauthorized access |
| -3 | Sentence locked by another user |
| -4 | Invalid sentence/word index |
| -5 | File already exists |
| -6 | Sentence not found |
| -7 | Storage server unavailable |
| -8 | Name server unavailable |
| -9 | Permission denied |
| -10 | Invalid command |
| -11 | Connection failed |
| -12 | Server capacity reached |

## Logging

All components log operations with timestamps:
```
[2025-10-10 14:32:15] [NM] Client registered: user1 (ID: 0)
[2025-10-10 14:32:20] [SS] File created: wowee.txt
[2025-10-10 14:32:25] [NM] File created: wowee.txt by user1 on SS 0
```

## Limitations and Assumptions

1. **Single Undo**: Only one level of undo per file
2. **Name Server**: Single point of failure (as per spec)
3. **File Size**: Optimized for text files
4. **Sentence Count**: Maximum 1000 sentences per file
5. **IP Address**: SS reports "127.0.0.1" (can be enhanced to detect actual IP)
6. **No SSL/TLS**: Plain TCP communication
7. **Username Uniqueness**: Assumed to be enforced by user

## Testing Recommendations

1. **Single Client**: Test basic operations (CREATE, READ, WRITE, DELETE)
2. **Multiple Clients**: Test concurrent access and sentence locking
3. **Multiple Storage Servers**: Test load distribution and failover
4. **Edge Cases**: Empty files, invalid indices, unauthorized access
5. **Stress Test**: Many files, many concurrent operations
6. **Server Restart**: Test data persistence

## Future Enhancements

- [ ] Replication for fault tolerance
- [ ] Multi-level undo/redo
- [ ] File encryption
- [ ] Compression for large files
- [ ] Search within file content
- [ ] File versioning
- [ ] Real-time notifications
- [ ] Web-based interface

## License

This is an academic project for Operating Systems and Networks course.

## Authors

Implementation follows the specification provided in the assignment documentation.
