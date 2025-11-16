# DOCS++ OSN - System Architecture Diagrams

## High-Level System Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                     DOCS++ OSN - Distributed File System         │
└─────────────────────────────────────────────────────────────────┘

                              ┌──────────────────┐
                              │  Name Server (NM) │
                              │   Port: 8080     │
                              │                  │
                              │ - File Metadata  │
                              │ - Client Registry│
                              │ - SS Registry    │
                              │ - LRU Cache      │
                              │ - Access Control │
                              └────────┬─────────┘
                                       │
                    ┌──────────────────┼──────────────────┐
                    │                  │                  │
         ┌──────────▼─────────┐ ┌─────▼──────────┐ ┌────▼───────────┐
         │ Storage Server 1   │ │ Storage Server │ │ Storage Server │
         │   Port: 9001       │ │   Port: 9002   │ │   Port: 900N   │
         │                    │ │                │ │                │
         │ - File Storage     │ │ - File Storage │ │ - File Storage │
         │ - Sentence Locking │ │ - Sentence Lock│ │ - Sentence Lock│
         │ - Undo Management  │ │ - Undo Mgmt    │ │ - Undo Mgmt    │
         └──────────┬─────────┘ └────────┬───────┘ └────────┬───────┘
                    │                    │                  │
                    └────────────────────┼──────────────────┘
                                         │
                    ┌────────────────────┼────────────────────┐
                    │                    │                    │
              ┌─────▼──────┐      ┌─────▼──────┐      ┌─────▼──────┐
              │  Client 1  │      │  Client 2  │      │  Client N  │
              │  (user1)   │      │  (user2)   │      │  (userN)   │
              │            │      │            │      │            │
              │ - CLI      │      │ - CLI      │      │ - CLI      │
              │ - Commands │      │ - Commands │      │ - Commands │
              └────────────┘      └────────────┘      └────────────┘
```

## Component Interaction Flow

### 1. System Initialization

```
Sequence: System Startup
────────────────────────────────────────

Time
 │
 │  [NM Starts]
 ├──────────────> Name Server initialized on port 8080
 │                ├─ Initialize storage arrays
 │                ├─ Create LRU cache
 │                └─ Start listening for connections
 │
 │  [SS1 Starts]
 ├──────────────> Storage Server 1 initialized
 │                ├─ Create storage directory
 │                └─ Connect to NM
 │                     │
 │                     └──> [Register with NM]
 │                           ├─ Send: SS_ID, IP, Ports
 │                           └─ Receive: Confirmation
 │
 │  [SS2 Starts]
 ├──────────────> Storage Server 2 initialized
 │                └─ Register with NM (same process)
 │
 │  [Client Starts]
 └──────────────> Client initialized
                  └─ Connect to NM
                       │
                       └──> [Register with NM]
                             ├─ Send: Username
                             └─ Receive: Client ID
```

### 2. File Creation Flow

```
┌────────┐                 ┌────────┐                 ┌────────┐
│ Client │                 │   NM   │                 │   SS   │
└───┬────┘                 └───┬────┘                 └───┬────┘
    │                          │                          │
    │ 1. CREATE filename       │                          │
    ├─────────────────────────>│                          │
    │                          │                          │
    │                          │ 2. Check if exists       │
    │                          │    Select SS (RR)        │
    │                          │    Update metadata       │
    │                          │                          │
    │ 3. SS Info (IP, Port)    │                          │
    │<─────────────────────────┤                          │
    │                          │                          │
    │ 4. CREATE filename       │                          │
    ├──────────────────────────┼─────────────────────────>│
    │                          │                          │
    │                          │         5. Create file   │
    │                          │            on disk       │
    │                          │                          │
    │ 6. SUCCESS               │                          │
    │<─────────────────────────┼──────────────────────────┤
    │                          │                          │
```

### 3. Read Operation Flow

```
┌────────┐                 ┌────────┐                 ┌────────┐
│ Client │                 │   NM   │                 │   SS   │
└───┬────┘                 └───┬────┘                 └───┬────┘
    │                          │                          │
    │ 1. READ filename         │                          │
    ├─────────────────────────>│                          │
    │                          │                          │
    │                          │ 2. Lookup file           │
    │                          │    Check cache           │
    │                          │    Get SS info           │
    │                          │                          │
    │ 3. SS Info (IP, Port)    │                          │
    │<─────────────────────────┤                          │
    │                          │                          │
    │ 4. READ filename         │                          │
    ├──────────────────────────┼─────────────────────────>│
    │                          │                          │
    │                          │         5. Load from disk│
    │                          │            Parse sentences│
    │                          │            Build content │
    │                          │                          │
    │ 6. File Content          │                          │
    │<─────────────────────────┼──────────────────────────┤
    │                          │                          │
```

### 4. Write Operation Flow (with Locking)

```
┌────────┐                 ┌────────┐                 ┌────────┐
│ Client │                 │   NM   │                 │   SS   │
└───┬────┘                 └───┬────┘                 └───┬────┘
    │                          │                          │
    │ 1. WRITE file s w data   │                          │
    ├─────────────────────────>│                          │
    │                          │                          │
    │ 2. SS Info               │                          │
    │<─────────────────────────┤                          │
    │                          │                          │
    │ 3. WRITE file s w data   │                          │
    ├──────────────────────────┼─────────────────────────>│
    │                          │                          │
    │                          │     4. Check if locked   │
    │                          │        If free:          │
    │                          │        ├─ Lock sentence  │
    │                          │        ├─ Save undo      │
    │                          │        ├─ Update word    │
    │                          │        └─ Save to disk   │
    │                          │                          │
    │ 5. SUCCESS               │                          │
    │<─────────────────────────┼──────────────────────────┤
    │                          │                          │
    │ 6. ETIIRM                │                          │
    ├──────────────────────────┼─────────────────────────>│
    │                          │                          │
    │                          │     7. Unlock sentence   │
    │                          │                          │
```

### 5. Concurrent Write Scenario

```
Client 1                     SS                     Client 2
   │                         │                         │
   │ WRITE file 0 0 "A"      │                         │
   ├────────────────────────>│                         │
   │                         │                         │
   │      [Lock sentence 0]  │                         │
   │      [owner = Client1]  │                         │
   │                         │                         │
   │ SUCCESS                 │                         │
   │<────────────────────────┤                         │
   │                         │                         │
   │         [Sentence 0 is LOCKED]                    │
   │                         │                         │
   │                         │   WRITE file 0 0 "B"    │
   │                         │<────────────────────────┤
   │                         │                         │
   │                         │   [Check lock: owned    │
   │                         │    by Client1]          │
   │                         │                         │
   │                         │   ERR_FILE_LOCKED       │
   │                         │────────────────────────>│
   │                         │                         │
   │ ETIIRM                  │                         │
   ├────────────────────────>│                         │
   │                         │                         │
   │      [Unlock sentence]  │                         │
   │                         │                         │
   │                         │   WRITE file 0 0 "B"    │
   │                         │<────────────────────────┤
   │                         │                         │
   │                         │   [Lock available]      │
   │                         │   [Perform write]       │
   │                         │                         │
   │                         │   SUCCESS               │
   │                         │────────────────────────>│
```

## Data Structure Layouts

### Name Server Memory Layout

```
┌─────────────────────────────────────────────────────────┐
│                    Name Server RAM                      │
├─────────────────────────────────────────────────────────┤
│                                                         │
│  Storage Server Registry [MAX_STORAGE_SERVERS = 50]    │
│  ┌──────────────────────────────────────────────┐      │
│  │ SS[0]: {id=0, ip="127.0.0.1", port=9001,...} │      │
│  │ SS[1]: {id=1, ip="127.0.0.1", port=9002,...} │      │
│  │ SS[2]: ...                                   │      │
│  └──────────────────────────────────────────────┘      │
│                                                         │
│  Client Registry [MAX_CLIENTS = 100]                   │
│  ┌──────────────────────────────────────────────┐      │
│  │ Client[0]: {id=0, username="user1", ...}     │      │
│  │ Client[1]: {id=1, username="user2", ...}     │      │
│  │ Client[2]: ...                               │      │
│  └──────────────────────────────────────────────┘      │
│                                                         │
│  File Metadata [MAX_FILES = 500000]                    │
│  ┌──────────────────────────────────────────────┐      │
│  │ File[0]: {name="f1.txt", owner="user1",      │      │
│  │           ss_id=0, size=420, access_list={}} │      │
│  │ File[1]: {name="f2.txt", ...}                │      │
│  └──────────────────────────────────────────────┘      │
│                                                         │
│  LRU Cache [CACHE_SIZE = 100]                          │
│  ┌──────────────────────────────────────────────┐      │
│  │ Cache[0]: {filename="hot.txt", idx=5,        │      │
│  │            access_time=1234567890}           │      │
│  │ Cache[1]: ...                                │      │
│  └──────────────────────────────────────────────┘      │
│                                                         │
└─────────────────────────────────────────────────────────┘
```

### Storage Server Memory Layout

```
┌─────────────────────────────────────────────────────────┐
│                  Storage Server RAM                     │
├─────────────────────────────────────────────────────────┤
│                                                         │
│  File Storage [MAX_FILES_PER_SERVER = 10000]           │
│  ┌──────────────────────────────────────────────┐      │
│  │ FileData[0]:                                 │      │
│  │   filename = "test.txt"                      │      │
│  │   sentence_count = 3                         │      │
│  │   sentences[] = [                            │      │
│  │     {content="Hello.", locked=0, ...},       │      │
│  │     {content="World!", locked=1,             │      │
│  │      locked_by="user1", ...},                │      │
│  │     {content="Bye.", locked=0, ...}          │      │
│  │   ]                                          │      │
│  │   undo_stack = {content="...", ...}          │      │
│  │   file_lock = <mutex>                        │      │
│  │                                              │      │
│  │ FileData[1]: ...                             │      │
│  └──────────────────────────────────────────────┘      │
│                                                         │
└─────────────────────────────────────────────────────────┘

Disk Storage:
┌─────────────────────────────────────────────────────────┐
│  storage/                                               │
│  ├── test.txt   → "Hello. World! Bye."                  │
│  ├── data.txt   → "Line 1. Line 2!"                     │
│  └── note.txt   → "Sample content."                     │
└─────────────────────────────────────────────────────────┘
```

## Thread Model

### Name Server Threading

```
Main Thread                Worker Threads (N)
     │                           │
     │ accept()                  │
     ├──────────────────────────>│ Thread 1: Handle Client Request
     │                           │   ├─ Parse request
     │                           │   ├─ Lookup metadata
     │                           │   ├─ Update cache
     │                           │   └─ Send response
     │                           │
     │ accept()                  │
     ├──────────────────────────>│ Thread 2: Handle SS Registration
     │                           │   ├─ Add to registry
     │                           │   └─ Send confirmation
     │                           │
     │ accept()                  │
     ├──────────────────────────>│ Thread 3: Handle Client Request
     │                           │
     └─ [Continuous loop]        └─ [Each thread detached]
```

### Synchronization Model

```
Resource                    Protection
────────────────────────────────────────────────────────
storage_servers[]           pthread_mutex_t ss_lock
clients[]                   pthread_mutex_t client_lock
files[]                     pthread_mutex_t file_lock
cache[]                     pthread_mutex_t cache_lock
FileData.sentences[]        FileData.file_lock
Sentence.is_locked          Logical (flag + username)
```

## Network Protocol

### Request Structure (sent over TCP)

```
┌─────────────────────────────────────────────────────┐
│                   Request Packet                    │
├─────────────────────────────────────────────────────┤
│ op_code          : int     (4 bytes)                │
│ username         : char[64] (64 bytes)              │
│ filename         : char[512] (512 bytes)            │
│ sentence_index   : int     (4 bytes)                │
│ word_index       : int     (4 bytes)                │
│ data             : char[65536] (65536 bytes)        │
│ data_len         : int     (4 bytes)                │
│ client_id        : int     (4 bytes)                │
│ ss_id            : int     (4 bytes)                │
├─────────────────────────────────────────────────────┤
│ Total Size: ~66 KB                                  │
└─────────────────────────────────────────────────────┘
```

### Response Structure (sent over TCP)

```
┌─────────────────────────────────────────────────────┐
│                  Response Packet                    │
├─────────────────────────────────────────────────────┤
│ status           : int     (4 bytes)                │
│ message          : char[65536] (65536 bytes)        │
│ ss_ip            : char[16] (16 bytes)              │
│ ss_port          : int     (4 bytes)                │
│ data_len         : int     (4 bytes)                │
│ metadata         : FileMetadata (~1 KB)             │
├─────────────────────────────────────────────────────┤
│ Total Size: ~66 KB                                  │
└─────────────────────────────────────────────────────┘
```

## File State Diagram

```
         ┌─────────────┐
    ────>│ Non-Existent│
         └──────┬──────┘
                │
                │ CREATE
                │
         ┌──────▼──────┐
         │    Empty    │
         │   (0 bytes) │
         └──────┬──────┘
                │
                │ [Add content manually/WRITE]
                │
         ┌──────▼──────┐
         │  Populated  │◄────┐
         │ (N sentences)      │
         └──────┬──────┘      │
                │              │
    ┌───────────┼───────────┐ │
    │           │           │ │
    │ READ      │ WRITE     │ │ UNDO
    │           │           │ │
    ▼           ▼           ▼ │
[Display]  [Locked]    [Modified]
            Sentence        │
                │           │
                │ ETIIRM    │
                │           │
                └───────────┘
```

## Access Control Matrix

```
File: document.txt
Owner: alice

User/Permission  │ Read │ Write │ Delete │
─────────────────┼──────┼───────┼────────┤
alice (owner)    │  ✓   │   ✓   │   ✓    │
bob              │  ✓   │   ✗   │   ✗    │
charlie          │  ✗   │   ✗   │   ✗    │
david            │  ✓   │   ✓   │   ✗    │
─────────────────┴──────┴───────┴────────┘

Implementation: access_list[client_id] = ACCESS_READ | ACCESS_WRITE
```

---

These diagrams illustrate the complete architecture and data flow of the DOCS++ OSN system.
