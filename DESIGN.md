# System Design Document
# DOCS++ OSN - Distributed File System

## Overview
This document describes the detailed design and implementation of the DOCS++ OSN Network File System.

## Design Decisions

### 1. Communication Protocol
- **TCP Sockets**: Chosen for reliability and ordered delivery
- **Binary Protocol**: Structures sent directly over sockets for efficiency
- **Synchronous Communication**: Simplifies error handling and state management

### 2. Data Structures

#### Name Server
- **Storage Server Registry**: Array-based for O(1) access by ID
- **Client Registry**: Array-based with username lookup
- **File Metadata**: Central array with all file information
- **LRU Cache**: For frequently accessed file lookups
  - Cache size: 100 entries
  - Updates on every file access
  - Evicts least recently used when full

#### Storage Server
- **File Storage**: Array of FileData structures
- **Sentence Array**: Each file has up to 1000 sentences
- **Sentence Locks**: Per-sentence mutex for concurrent writes
- **Undo Stack**: Single entry per file (simple implementation)

### 3. File Organization

Files are stored as plain text with sentence-based parsing:
- Delimiters: period (.), exclamation (!), question (?)
- Sentences stored separately for granular locking
- Words within sentences for WRITE operations

### 4. Concurrency Model

**Three-tier locking:**
1. **Global locks**: Protect shared data structures (ss_lock, client_lock, file_lock)
2. **File-level locks**: One mutex per file in storage
3. **Sentence-level locks**: Logical locks with username tracking

**WRITE Operation Flow:**
1. Client requests write
2. SS checks if sentence is locked
3. If free, locks sentence and stores username
4. Performs write operation
5. Returns success
6. Waits for ETIIRM from client
7. Unlocks sentence

This prevents:
- Lost updates (write-write conflicts)
- Allows concurrent reads
- Allows concurrent writes to different sentences

### 5. Access Control

**Two-level permissions:**
- Owner: Full read/write access
- Others: Granted by owner (read-only or read-write)

**Implementation:**
- Access list stored per file
- Indexed by client_id for O(1) lookup
- Enforced at Name Server level

### 6. Error Handling

**Comprehensive error codes** for all scenarios:
- File operations (not found, exists, locked)
- Access control (unauthorized, permission denied)
- System errors (connection failed, server full)

**Error propagation:**
- SS → Client: Direct error messages
- NM → Client: Error codes with descriptions
- Logging at each level for debugging

### 7. Efficient Search

**LRU Cache Implementation:**
```
Cache Entry: {filename, file_index, access_time}
Size: 100 entries

On file access:
  1. Check cache (O(n) for 100 entries ≈ O(1))
  2. If hit: update access_time, return index
  3. If miss: search file array, add to cache
  
On cache full:
  1. Find entry with minimum access_time
  2. Replace with new entry
```

**Benefits:**
- Reduces repeated searches through file array
- Common files accessed in O(1) time
- Recent files stay in cache

### 8. Storage Server Selection

**Round-robin allocation:**
```
ss_id = file_count % ss_count
```

**Advantages:**
- Simple load distribution
- No server becomes bottleneck
- Works well with dynamic SS addition

**Future Enhancement:**
- Capacity-based selection
- Geographic distribution
- Replication strategies

## Operation Flows

### CREATE Operation
```
Client                  NM                      SS
  |                     |                       |
  |----OP_CREATE------->|                       |
  |<---SS_INFO----------|                       |
  |                     |                       |
  |------------------OP_CREATE----------------->|
  |<-----------------SUCCESS--------------------|
```

### READ Operation
```
Client                  NM                      SS
  |                     |                       |
  |----OP_READ--------->|                       |
  |<---SS_INFO----------|                       |
  |                     |                       |
  |------------------OP_READ------------------->|
  |<-----------------FILE_CONTENT---------------|
```

### WRITE Operation
```
Client                  NM                      SS
  |                     |                       |
  |----OP_WRITE-------->|                       |
  |<---SS_INFO----------|                       |
  |                     |                       |
  |------------------OP_WRITE------------------>|
  |                     |           [Lock Sentence]
  |                     |           [Update Content]
  |<-----------------SUCCESS---------------------|
  |                     |                       |
  |------------------OP_ETIIRM----------------->|
  |                     |           [Unlock Sentence]
```

### STREAM Operation
```
Client                  NM                      SS
  |                     |                       |
  |----OP_STREAM------->|                       |
  |<---SS_INFO----------|                       |
  |                     |                       |
  |------------------OP_STREAM----------------->|
  |<-----------------WORD_1---------------------|
  |         [wait 100ms]                        |
  |<-----------------WORD_2---------------------|
  |         [wait 100ms]                        |
  |<-----------------WORD_N---------------------|
  |<-----------------STOP-----------------------|
```

## Scalability Considerations

### Current Limitations
- Single Name Server (single point of failure)
- Array-based storage (limited capacity)
- Linear search for some operations

### Possible Enhancements
1. **Name Server Replication**
   - Primary-backup configuration
   - Consensus protocols (Raft, Paxos)

2. **Better Data Structures**
   - Hash tables for O(1) lookups
   - B-trees for range queries

3. **Distributed Storage**
   - File sharding across multiple SS
   - Replication for fault tolerance

4. **Caching**
   - Client-side caching
   - Write-through/write-back policies

## Security Considerations

### Current Implementation
- Username-based authentication (simple)
- Owner-based access control
- No encryption

### Production Requirements
- Password authentication
- TLS/SSL for communication
- Encryption at rest
- Audit logging
- Rate limiting

## Testing Strategy

### Unit Tests
- File parsing (sentence detection)
- Word replacement
- Lock management
- Cache operations

### Integration Tests
- Client-NM communication
- Client-SS communication
- Multi-client scenarios
- Error handling

### Stress Tests
- Many concurrent clients
- Large files
- Many files
- Server restarts

## Performance Characteristics

### Time Complexity
- File lookup (cached): O(1)
- File lookup (uncached): O(n) where n = file_count
- Client lookup: O(m) where m = client_count
- Write operation: O(k) where k = words in sentence

### Space Complexity
- Name Server: O(f + c + s) where:
  - f = number of files
  - c = number of clients
  - s = number of storage servers
  
- Storage Server: O(f * s * w) where:
  - f = files per server
  - s = sentences per file
  - w = words per sentence

### Network Overhead
- Each operation: 2-3 round trips
  1. Client → NM (get location)
  2. Client → SS (perform operation)
  3. Client → SS (ETIIRM for writes)

## Conclusion

The system successfully implements all required functionalities with:
- Clean separation of concerns
- Proper error handling
- Comprehensive logging
- Concurrent access support
- Efficient caching

The modular design allows for future enhancements while maintaining the core functionality specified in the requirements.
