#!/bin/bash

# DOCS++ OSN - Automated Test Script
# This script demonstrates the system functionality

echo "========================================"
echo "DOCS++ OSN - Distributed File System"
echo "Automated Test Demonstration"
echo "========================================"
echo ""

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Check if system is built
if [ ! -f "./name_server" ] || [ ! -f "./storage_server" ] || [ ! -f "./client" ]; then
    echo -e "${RED}Error: System not built. Run 'make all' first.${NC}"
    exit 1
fi

# Create storage directory
mkdir -p storage

echo -e "${GREEN}Step 1: Starting Name Server on port 8080${NC}"
./name_server 8080 > logs/nm.log 2>&1 &
NM_PID=$!
sleep 2

if ! ps -p $NM_PID > /dev/null; then
    echo -e "${RED}Failed to start Name Server${NC}"
    exit 1
fi
echo -e "${GREEN}✓ Name Server started (PID: $NM_PID)${NC}"
echo ""

echo -e "${GREEN}Step 2: Starting Storage Servers${NC}"
./storage_server 127.0.0.1 8080 9001 > logs/ss1.log 2>&1 &
SS1_PID=$!
sleep 1

./storage_server 127.0.0.1 8080 9002 > logs/ss2.log 2>&1 &
SS2_PID=$!
sleep 1

./storage_server 127.0.0.1 8080 9003 > logs/ss3.log 2>&1 &
SS3_PID=$!
sleep 2

echo -e "${GREEN}✓ Storage Server 1 started (PID: $SS1_PID)${NC}"
echo -e "${GREEN}✓ Storage Server 2 started (PID: $SS2_PID)${NC}"
echo -e "${GREEN}✓ Storage Server 3 started (PID: $SS3_PID)${NC}"
echo ""

echo -e "${YELLOW}System is now running!${NC}"
echo ""
echo "You can now connect clients:"
echo "  ./client 127.0.0.1 8080"
echo ""
echo "Press Ctrl+C to stop all services"
echo ""

# Function to cleanup on exit
cleanup() {
    echo ""
    echo -e "${YELLOW}Shutting down services...${NC}"
    kill $NM_PID 2>/dev/null
    kill $SS1_PID 2>/dev/null
    kill $SS2_PID 2>/dev/null
    kill $SS3_PID 2>/dev/null
    echo -e "${GREEN}✓ All services stopped${NC}"
    exit 0
}

# Trap Ctrl+C
trap cleanup INT

# Keep script running
while true; do
    sleep 1
done
