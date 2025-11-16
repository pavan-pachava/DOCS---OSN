# Quick Reference Guide - DOCS++ OSN

## Quick Start (3 Steps)

```bash
# 1. Build
make all

# 2. Start servers (in separate terminals)
./name_server 8080                      # Terminal 1
./storage_server 127.0.0.1 8080 9001    # Terminal 2
./storage_server 127.0.0.1 8080 9002    # Terminal 3 (optional)

# 3. Start client
./client 127.0.0.1 8080                 # Terminal 4
```

## Command Cheat Sheet

| Command | Description | Example |
|---------|-------------|---------|
| `VIEW` | List your files | `VIEW` |
| `VIEW -a` | List all files | `VIEW -a` |
| `VIEW -l` | List with details | `VIEW -l` |
| `VIEW -al` | All files with details | `VIEW -al` |
| `CREATE <file>` | Create new file | `CREATE note.txt` |
| `READ <file>` | Display content | `READ note.txt` |
| `WRITE <file> <s> <w> <text>` | Update word | `WRITE note.txt 0 0 Hello` |
| `DELETE <file>` | Delete file | `DELETE note.txt` |
| `INFO <file>` | Show metadata | `INFO note.txt` |
| `STREAM <file>` | Stream content | `STREAM note.txt` |
| `UNDO <file>` | Revert last change | `UNDO note.txt` |
| `LIST` | Show all users | `LIST` |
| `ADDACCESS -R <file> <user>` | Grant read | `ADDACCESS -R note.txt bob` |
| `ADDACCESS -W <file> <user>` | Grant write | `ADDACCESS -W note.txt bob` |
| `REMACCESS <file> <user>` | Remove access | `REMACCESS note.txt bob` |
| `EXEC <file>` | Execute as script | `EXEC script.txt` |
| `help` | Show help | `help` |
| `exit` | Quit client | `exit` |

## Port Reference

| Component | Default Port | Configurable |
|-----------|--------------|--------------|
| Name Server | 8080 | Yes (argument) |
| Storage Server 1 | 9001 | Yes (argument) |
| Storage Server 2 | 9002 | Yes (argument) |
| Storage Server N | 900N | Yes (argument) |

## File Indices

### Sentences (indexed from 0)
```
Sentence 0: "Hello world."
Sentence 1: "How are you?"
Sentence 2: "I am fine!"
```

### Words (indexed from 0 within sentence)
```
Sentence: "The quick brown fox"
Word 0: "The"
Word 1: "quick"
Word 2: "brown"
Word 3: "fox"
```

## Error Codes

| Code | Message |
|------|---------|
| 0 | Success |
| -1 | File not found |
| -2 | Unauthorized access |
| -3 | Sentence locked |
| -4 | Invalid index |
| -5 | File exists |
| -9 | Permission denied |

## Common Workflows

### Create and Edit File
```
CREATE myfile.txt
[Manually add content to storage/myfile.txt]
READ myfile.txt
WRITE myfile.txt 0 0 NewWord
ETIIRM
READ myfile.txt
```

### Share File
```
CREATE shared.txt
ADDACCESS -R shared.txt alice
ADDACCESS -W shared.txt bob
INFO shared.txt
```

### Multiple Clients
```
# Client 1
CREATE data.txt
WRITE data.txt 0 0 Starting
[Don't send ETIIRM - keep locked]

# Client 2
WRITE data.txt 0 0 Blocked
[Will fail - sentence locked]

# Client 1
ETIIRM
[Now unlocked]

# Client 2
WRITE data.txt 0 0 Success
ETIIRM
```

## Sentence Delimiters

Files are split into sentences at: `. ! ?`

Examples:
```
"Hello. World!" → 2 sentences
"Wait... what?" → 2 sentences
"Yes!" → 1 sentence
"e.g. this" → 2 sentences (treats e.g. as sentence end)
```

## Directory Structure

```
DOCS++ OSN/
├── common.h              # Shared definitions
├── common.c              # Shared utilities
├── name_server.c         # Name Server
├── storage_server.c      # Storage Server
├── client.c              # Client
├── Makefile              # Build system
├── README.md             # Main documentation
├── DESIGN.md             # Architecture
├── TESTING.md            # Test guide
├── SUMMARY.md            # Implementation summary
├── run_system.sh         # Startup script
├── setup.sh              # Setup script
├── storage/              # File storage (created at runtime)
└── logs/                 # Log files (created at runtime)
```

## Makefile Targets

```bash
make all          # Build everything
make clean        # Remove build artifacts
make run-nm       # Start Name Server
make run-ss       # Start Storage Server (example)
make run-client   # Start Client
make setup        # Create directories
```

## Debugging Tips

**Check if server is running:**
```bash
netstat -tulpn | grep 8080
ps aux | grep name_server
```

**View logs in real-time:**
```bash
tail -f logs/nm.log
tail -f logs/ss1.log
```

**Kill stuck processes:**
```bash
killall name_server storage_server client
pkill -f "name_server|storage_server|client"
```

**Check file contents:**
```bash
ls -la storage/
cat storage/filename.txt
```

## Common Issues

**"Address already in use"**
```bash
# Kill process using port
lsof -ti:8080 | xargs kill -9
```

**"Connection refused"**
- Ensure Name Server started first
- Check correct IP and port
- Verify server is running

**"File not found"**
- File must exist (use CREATE first)
- Check VIEW to see available files

**"Permission denied"**
- Only owner can delete
- Need write access to modify
- Use ADDACCESS to grant permissions

**WRITE hangs**
- Remember to send ETIIRM after WRITE
- Another user may have sentence locked

## Performance Tips

1. **Use multiple Storage Servers** - Distributes load
2. **Cache frequently accessed files** - Automatic LRU caching
3. **Batch operations** - Script multiple commands
4. **Monitor server resources** - Use `top` or `htop`

## Security Notes

⚠️ **Current Implementation:**
- No passwords (username only)
- No encryption
- Suitable for trusted networks only

🔒 **For Production:**
- Add authentication
- Implement TLS/SSL
- Add audit logging
- Rate limiting

## Testing Checklist

- [ ] Name Server starts successfully
- [ ] Storage Servers register with NM
- [ ] Client can register with username
- [ ] CREATE file works
- [ ] READ file shows content
- [ ] WRITE updates correctly
- [ ] DELETE removes file
- [ ] Multiple clients work concurrently
- [ ] Access control enforced
- [ ] Sentence locking prevents conflicts
- [ ] UNDO reverts changes
- [ ] STREAM displays word-by-word
- [ ] INFO shows metadata
- [ ] LIST shows all users

## Support

For issues or questions:
1. Check TESTING.md for detailed test scenarios
2. Review DESIGN.md for architecture details
3. Read logs in logs/ directory
4. Verify all requirements in README.md

---

**Quick Tip:** Type `help` in the client for a list of all commands!

**Remember:** 
- Start Name Server FIRST
- Then Storage Servers
- Finally Clients
- Always send ETIIRM after WRITE
