# GroupChat C++ — Multi-threaded Chat Rooms via TCP Sockets

A terminal-based group chat application written in **C++17** using raw POSIX sockets and `std::thread` for multi-threading. Users can create/join chat rooms protected by optional passkeys.

---

## Features
- Multi-client TCP server (one `std::thread` per client)
- Multiple named **chat rooms** (including a default `#general`)
- Optional **passkey** protection per room (set/changed by room admin)
- Last-5-message **history replay** on join
- Clean `/command` interface
- Handles abrupt disconnects gracefully

---

## Build

Requires: `g++` with C++17, Linux/macOS

```bash
mkdir -p build
make
```

Binaries are placed in `build/`.

---

## Run

**Terminal 1 — Start the server:**
```bash
./build/server
```

**Terminal 2, 3, … — Start clients:**
```bash
./build/client              # connects to 127.0.0.1:8080
./build/client 192.168.x.x  # connect to remote server
```

---

## Commands

| Command | Description |
|---|---|
| `/register <username>` | Register your display name |
| `/rooms` | List all rooms with member count |
| `/create <room> [passkey]` | Create a room (passkey optional) |
| `/join <room> [passkey]` | Join a room |
| `/leave` | Leave current room |
| `/passkey <key>` | Update passkey (admin only) |
| `/passkey` | Remove passkey — make room public (admin only) |
| `/help` | Show all commands |
| `/quit` | Disconnect |
| `<any text>` | Send message to current room |

---

## Project Structure

```
group_chat_cpp/
├── include/
│   ├── server.h      # Server class declaration
│   └── client.h      # Client class declaration
├── src/
│   ├── server.cpp    # Server logic (rooms, commands, broadcast)
│   ├── server_main.cpp
│   ├── client.cpp    # Client recv/send threads
│   └── client_main.cpp
├── build/            # Compiled binaries (after make)
├── Makefile
└── README.md
```

---

## Design Notes
- **Multi-threading**: each connected client runs in its own detached thread; a `std::mutex` protects shared state.
- **Rooms**: stored as `std::map<string, ChatRoom>`; each room tracks its members (socket fds), admin, passkey, and message history.
- **Passkey auth**: checked at join time; only the room creator (admin) can change or remove it.
