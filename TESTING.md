# Testing Guide for DOCS++ OSN

## Prerequisites
- Linux/Unix environment
- GCC with pthread support
- Multiple terminal windows

## Build Instructions

```bash
# Navigate to project directory
cd "DOCS++ OSN"

# Clean any previous builds
make clean

# Build all components
make all

# Setup directories
mkdir -p logs storage
```

## Test Scenarios

### Test 1: Basic System Startup

**Terminal 1 - Name Server:**
```bash
./name_server 8080
```

Expected output:
```
[YYYY-MM-DD HH:MM:SS] [NM] Name Server starting on port 8080
[YYYY-MM-DD HH:MM:SS] [NM] Name Server ready and listening...
```

**Terminal 2 - Storage Server 1:**
```bash
./storage_server 127.0.0.1 8080 9001
```

Expected output:
```
[YYYY-MM-DD HH:MM:SS] [SS] Storage Server starting...
[YYYY-MM-DD HH:MM:SS] [SS] Registered with Name Server: Storage Server registered with ID: 0
[YYYY-MM-DD HH:MM:SS] [SS] Storage Server ready on port 9001
```

**Terminal 3 - Storage Server 2:**
```bash
./storage_server 127.0.0.1 8080 9002
```

**Terminal 4 - Client:**
```bash
./client 127.0.0.1 8080
```

Enter username when prompted: `user1`

Expected output:
```
Enter username: user1
Client registered with ID: 0

Welcome to DOCS++ OSN - Distributed File System
Type 'help' for available commands
```

### Test 2: File Creation and Reading

In the client terminal:

```
Client: CREATE test.txt
File Created Successfully!

Client: VIEW
--> test.txt

Client: READ test.txt
[empty output - file is empty]

Client: INFO test.txt
--> File: test.txt
--> Owner: user1
--> Created: [timestamp]
--> Last Modified: [timestamp]
--> Size: 0 bytes
--> Access: user1 (RW)
```

### Test 3: Writing to Files

```
Client: WRITE test.txt 0 0 Hello.
ERROR: Sentence index out of range.
[File is empty, so we need to add content first]
```

For writing, we need to first populate the file. Let's create a new test:

```
Client: CREATE story.txt
File Created Successfully!
```

Now manually add content to storage/story.txt:
```
I am a student. I love programming!
```

```
Client: READ story.txt
I am a student. I love programming!

Client: WRITE story.txt 0 0 We
Write Successful!
Client: ETIIRM

Client: READ story.txt
We am a student. I love programming!

Client: WRITE story.txt 0 1 are
Write Successful!
Client: ETIIRM

Client: READ story.txt
We are a student. I love programming!
```

### Test 4: Multiple Clients and Access Control

**Terminal 5 - Client 2:**
```bash
./client 127.0.0.1 8080
```
Enter username: `user2`

**In Client 1 (user1):**
```
Client: VIEW
--> test.txt
--> story.txt

Client: ADDACCESS -R story.txt user2
Access granted successfully!
```

**In Client 2 (user2):**
```
Client: VIEW
[no files shown - user2 has no files]

Client: VIEW -a
--> test.txt
--> story.txt

Client: READ story.txt
We are a student. I love programming!

Client: WRITE story.txt 0 0 They
ERROR: Permission denied
[user2 only has read access]
```

**In Client 1 (user1):**
```
Client: ADDACCESS -W story.txt user2
Access granted successfully!
```

**In Client 2 (user2):**
```
Client: WRITE story.txt 0 0 They
Write Successful!
Client: ETIIRM

Client: READ story.txt
They are a student. I love programming!
```

### Test 5: Concurrent Write Locking

**In Client 1:**
```
Client: WRITE story.txt 1 0 Testing
Write Successful!
[Don't send ETIIRM yet - keep sentence locked]
```

**In Client 2:**
```
Client: WRITE story.txt 1 0 Another
ERROR: Sentence is locked by another user
```

**In Client 1:**
```
Client: ETIIRM
[Sentence now unlocked]
```

**In Client 2:**
```
Client: WRITE story.txt 1 0 Another
Write Successful!
Client: ETIIRM
```

### Test 6: Streaming

Create a file with content:
```
Client: CREATE poem.txt
File Created Successfully!
```

Add content to storage/poem.txt:
```
Roses are red. Violets are blue. Sugar is sweet. And so are you.
```

```
Client: STREAM poem.txt
Roses are red . Violets are blue . Sugar is sweet . And so are you .
[Words appear with 0.1 second delay]
```

### Test 7: Undo Operation

```
Client: READ story.txt
They are a student. I love programming!

Client: WRITE story.txt 0 0 We
Write Successful!
Client: ETIIRM

Client: READ story.txt
We are a student. I love programming!

Client: UNDO story.txt
Undo Successful!

Client: READ story.txt
They are a student. I love programming!
```

### Test 8: File Deletion

**In Client 1 (owner):**
```
Client: DELETE test.txt
File 'test.txt' deleted successfully!

Client: VIEW
--> story.txt

Client: READ test.txt
Error: File not found
```

**In Client 2 (non-owner):**
```
Client: DELETE story.txt
Error: Only owner can delete file
```

### Test 9: Executable Files

Create an executable file:
```
Client: CREATE script.txt
File Created Successfully!
```

Add shell commands to storage/script.txt:
```bash
echo "Running diagnostics..."
ls
echo "Done!"
```

Make it executable:
```bash
chmod +x storage/script.txt
```

```
Client: EXEC script.txt
Running diagnostics...
script.txt
story.txt
Done!
```

### Test 10: List Users

```
Client: LIST
--> user1
--> user2
```

### Test 11: View with Flags

```
Client: VIEW -l
--------------------------------------------------------
| Filename | Words | Chars | Last Access Time | Owner |
|-----------+-------+-------+------------------+-------|
| story.txt |    69 |   420 | 2025-10-10 14:32 | user1 |
--------------------------------------------------------

Client: VIEW -a
--> story.txt
--> poem.txt

Client: VIEW -al
[All files with details]
```

### Test 12: Stress Test - Multiple Operations

Run multiple clients simultaneously and perform various operations to test:
- Concurrent reads (should all succeed)
- Concurrent writes to different sentences (should succeed)
- Concurrent writes to same sentence (one should wait/fail)
- File creation during reads
- Server disconnections

### Test 13: Storage Server Failure

**Simulate SS failure:**
1. Start system with 2 storage servers
2. Create files on both (they'll be distributed)
3. Kill one storage server
4. Try to access files on the dead server
   - Should get "Storage server unavailable" error
5. Files on the alive server should work fine

### Test 14: Edge Cases

```
# Empty filename
Client: CREATE 
[Should handle gracefully]

# Special characters in content
Client: WRITE story.txt 0 0 Hello@#$%
[Should work]

# Very long filename
Client: CREATE averylongfilenamethatshouldstillwork.txt
[Should work up to limit]

# Invalid indices
Client: WRITE story.txt 999 999 test
ERROR: Sentence index out of range

Client: WRITE story.txt 0 999 test
ERROR: Word index out of range
```

### Test 15: Sentence Delimiter Edge Cases

Create test_delimiters.txt with:
```
This is one. This is two! Is this three? Yes.
Wait... really? Um... okay.
```

```
Client: READ test_delimiters.txt
[Should show all content]

Client: WRITE test_delimiters.txt 0 0 That
[Should replace "This" in first sentence]

Client: WRITE test_delimiters.txt 1 0 That
[Should replace "This" in second sentence]
```

## Performance Testing

### Measure Response Time

```bash
# Create a timing script
time ./client 127.0.0.1 8080 << EOF
user1
VIEW
READ story.txt
CREATE perf_test.txt
DELETE perf_test.txt
exit
EOF
```

### Load Testing

Create a script to launch multiple clients:
```bash
for i in {1..10}; do
    ./client 127.0.0.1 8080 << EOF &
user$i
CREATE file_$i.txt
VIEW
exit
EOF
done
wait
```

## Debugging Tips

1. **Check logs:**
   - Name Server: Should show all registration and requests
   - Storage Servers: Should show file operations
   
2. **Verify connections:**
   ```bash
   netstat -tulpn | grep -E '8080|9001|9002'
   ```

3. **Monitor file storage:**
   ```bash
   ls -la storage/
   cat storage/filename.txt
   ```

4. **Use Wireshark:**
   - Capture on loopback interface
   - Filter: tcp.port == 8080 || tcp.port == 9001

5. **Add debug prints:**
   - Uncomment/add printf statements in code
   - Rebuild with debug symbols: make CFLAGS="-g -DDEBUG"

## Expected Behavior Summary

✅ **Should Work:**
- Multiple clients reading same file
- Multiple clients writing different sentences
- Owner deleting own files
- Granting/revoking access
- Streaming large files
- Undo after write
- Creating many files
- Long filenames (up to limit)
- Special characters in content

❌ **Should Fail Gracefully:**
- Non-owner deleting files
- Writing without access
- Invalid indices
- Reading non-existent files
- Connecting to dead servers
- Writing to locked sentences

## Cleanup After Testing

```bash
# Stop all processes
killall name_server storage_server client

# Clean build artifacts
make clean

# Remove storage files
rm -rf storage/*

# Remove logs
rm -rf logs/*
```

## Troubleshooting

**Problem:** "Address already in use"
**Solution:** 
```bash
kill $(lsof -t -i:8080)
kill $(lsof -t -i:9001)
```

**Problem:** Storage server won't connect to NM
**Solution:** 
- Ensure NM started first
- Check NM is listening: `netstat -tulpn | grep 8080`
- Verify IP address is correct

**Problem:** Files not persisting
**Solution:**
- Check storage/ directory exists
- Verify write permissions
- Check SS logs for errors

**Problem:** Client hangs on WRITE
**Solution:**
- Remember to send ETIIRM after write
- Check if sentence is locked by another user
- Verify SS is responding
