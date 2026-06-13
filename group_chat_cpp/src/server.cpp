#include "../include/server.h"
#include <sstream>
#include <algorithm>
#include <cstring>
#include <sys/socket.h>
#include <fcntl.h>

// ─────────────────────────────────────────────
// Helpers
// ─────────────────────────────────────────────
static std::vector<std::string> split(const std::string& s, char delim) {
    std::vector<std::string> tokens;
    std::stringstream ss(s);
    std::string tok;
    while (std::getline(ss, tok, delim))
        if (!tok.empty()) tokens.push_back(tok);
    return tokens;
}

static std::string trim(const std::string& s) {
    size_t l = s.find_first_not_of(" \t\r\n");
    size_t r = s.find_last_not_of(" \t\r\n");
    return (l == std::string::npos) ? "" : s.substr(l, r - l + 1);
}

// ─────────────────────────────────────────────
// Constructor / Destructor
// ─────────────────────────────────────────────
Server::Server() {
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) { perror("socket"); exit(1); }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(PORT);

    if (bind(server_fd, (sockaddr*)&addr, sizeof(addr)) < 0) { perror("bind"); exit(1); }
    if (listen(server_fd, MAX_CLIENTS) < 0) { perror("listen"); exit(1); }

    std::cout << "[Server] Listening on port " << PORT << "\n";

    // Create a default public room
    rooms["general"] = {"general", "", {}, -1, {}};
}

Server::~Server() { close(server_fd); }

// ─────────────────────────────────────────────
// Run
// ─────────────────────────────────────────────
void Server::run() { accept_clients(); }

void Server::accept_clients() {
    while (true) {
        sockaddr_in client_addr{};
        socklen_t len = sizeof(client_addr);
        int client_fd = accept(server_fd, (sockaddr*)&client_addr, &len);
        if (client_fd < 0) { perror("accept"); continue; }

        {
            std::lock_guard<std::mutex> lk(mtx);
            clients[client_fd] = {client_fd, "", "", false};
        }

        std::cout << "[Server] New connection fd=" << client_fd << "\n";
        std::thread(&Server::handle_client, this, client_fd).detach();
    }
}

// ─────────────────────────────────────────────
// Per-client loop
// ─────────────────────────────────────────────
void Server::handle_client(int fd) {
    send_to(fd, "=== Welcome to GroupChat C++ ===\n"
                "Type /help for available commands.\n"
                "First, register: /register <username>\n");
    char buf[BUFFER_SIZE];
    while (true) {
        memset(buf, 0, BUFFER_SIZE);
        int n = recv(fd, buf, BUFFER_SIZE - 1, 0);
        if (n <= 0) { remove_client(fd); return; }
        process_command(fd, trim(std::string(buf, n)));
    }
}

// ─────────────────────────────────────────────
// Command router
// ─────────────────────────────────────────────
void Server::process_command(int fd, const std::string& input) {
    if (input.empty()) return;

    if (input[0] == '/') {
        auto parts = split(input.substr(1), ' ');
        if (parts.empty()) return;
        std::string cmd = parts[0];

        if (cmd == "register") {
            cmd_register(fd, parts.size() > 1 ? parts[1] : "");
        } else if (cmd == "create") {
            std::string passkey = parts.size() > 2 ? parts[2] : "";
            cmd_create_room(fd, parts.size() > 1 ? parts[1] : "", passkey);
        } else if (cmd == "join") {
            std::string passkey = parts.size() > 2 ? parts[2] : "";
            cmd_join_room(fd, parts.size() > 1 ? parts[1] : "", passkey);
        } else if (cmd == "leave") {
            cmd_leave_room(fd);
        } else if (cmd == "rooms") {
            cmd_list_rooms(fd);
        } else if (cmd == "passkey") {
            cmd_set_passkey(fd, parts.size() > 1 ? parts[1] : "");
        } else if (cmd == "help") {
            cmd_help(fd);
        } else if (cmd == "quit") {
            remove_client(fd);
        } else {
            send_to(fd, "[!] Unknown command. Type /help\n");
        }
    } else {
        cmd_send_msg(fd, input);
    }
}

// ─────────────────────────────────────────────
// Commands
// ─────────────────────────────────────────────
void Server::cmd_register(int fd, const std::string& username) {
    if (username.empty()) { send_to(fd, "[!] Usage: /register <username>\n"); return; }

    std::lock_guard<std::mutex> lk(mtx);
    for (auto& [cfd, c] : clients)
        if (c.username == username) { send_to(fd, "[!] Username taken.\n"); return; }

    clients[fd].username      = username;
    clients[fd].authenticated = true;
    send_to(fd, "[+] Registered as '" + username + "'. Use /rooms to list rooms.\n");
}

void Server::cmd_create_room(int fd, const std::string& room, const std::string& passkey) {
    if (room.empty()) { send_to(fd, "[!] Usage: /create <room> [passkey]\n"); return; }
    std::lock_guard<std::mutex> lk(mtx);
    if (!clients[fd].authenticated) { send_to(fd, "[!] Register first.\n"); return; }
    if (rooms.count(room)) { send_to(fd, "[!] Room already exists.\n"); return; }

    rooms[room] = {room, passkey, {}, fd, {}};
    send_to(fd, "[+] Room '" + room + "' created." +
                (passkey.empty() ? "" : " Passkey set.") + "\n");
}

void Server::cmd_join_room(int fd, const std::string& room, const std::string& passkey) {
    if (room.empty()) { send_to(fd, "[!] Usage: /join <room> [passkey]\n"); return; }
    std::lock_guard<std::mutex> lk(mtx);
    if (!clients[fd].authenticated) { send_to(fd, "[!] Register first.\n"); return; }
    if (!rooms.count(room)) { send_to(fd, "[!] Room not found.\n"); return; }

    auto& r = rooms[room];
    if (!r.passkey.empty() && r.passkey != passkey) {
        send_to(fd, "[!] Wrong passkey.\n"); return;
    }

    // Leave current room
    if (!clients[fd].current_room.empty()) {
        std::string old = clients[fd].current_room;
        rooms[old].members.erase(fd);
        broadcast_to_room(old, "[-] " + clients[fd].username + " left.\n", fd);
    }

    r.members.insert(fd);
    clients[fd].current_room = room;

    send_to(fd, "[+] Joined #" + room + (r.admin_fd == fd ? " (you are admin)" : "") + "\n");

    // Replay last 5 messages
    if (!r.history.empty()) {
        send_to(fd, "--- Recent messages ---\n");
        int start = std::max(0, (int)r.history.size() - 5);
        for (int i = start; i < (int)r.history.size(); i++)
            send_to(fd, r.history[i]);
        send_to(fd, "-----------------------\n");
    }
    broadcast_to_room(room, "[+] " + clients[fd].username + " joined.\n", fd);
}

void Server::cmd_leave_room(int fd) {
    std::lock_guard<std::mutex> lk(mtx);
    std::string room = clients[fd].current_room;
    if (room.empty()) { send_to(fd, "[!] You are not in any room.\n"); return; }

    rooms[room].members.erase(fd);
    broadcast_to_room(room, "[-] " + clients[fd].username + " left the room.\n", fd);
    clients[fd].current_room = "";
    send_to(fd, "[+] Left #" + room + "\n");
}

void Server::cmd_list_rooms(int fd) {
    std::lock_guard<std::mutex> lk(mtx);
    std::string msg = "--- Available Rooms ---\n";
    for (auto& [name, r] : rooms) {
        msg += "  #" + name + "  [" + std::to_string(r.members.size()) + " members]";
        msg += r.passkey.empty() ? "  (public)\n" : "  (private)\n";
    }
    msg += "-----------------------\n";
    send_to(fd, msg);
}

void Server::cmd_send_msg(int fd, const std::string& msg) {
    std::lock_guard<std::mutex> lk(mtx);
    if (!clients[fd].authenticated) { send_to(fd, "[!] Register first.\n"); return; }
    std::string room = clients[fd].current_room;
    if (room.empty()) { send_to(fd, "[!] Join a room first: /join <room>\n"); return; }

    std::string full = "[" + clients[fd].username + "] " + msg + "\n";
    rooms[room].history.push_back(full);
    broadcast_to_room(room, full, -1); // -1 = send to all including sender
}

void Server::cmd_set_passkey(int fd, const std::string& passkey) {
    std::lock_guard<std::mutex> lk(mtx);
    std::string room = clients[fd].current_room;
    if (room.empty()) { send_to(fd, "[!] Join a room first.\n"); return; }
    if (rooms[room].admin_fd != fd) { send_to(fd, "[!] Only admin can set passkey.\n"); return; }

    rooms[room].passkey = passkey;
    send_to(fd, passkey.empty() ? "[+] Passkey removed (public room).\n"
                                : "[+] Passkey updated.\n");
}

void Server::cmd_help(int fd) {
    send_to(fd,
        "─── Commands ───────────────────────────────\n"
        "/register <username>        Register with a username\n"
        "/rooms                      List all chat rooms\n"
        "/create  <room> [passkey]   Create a new room (optional passkey)\n"
        "/join    <room> [passkey]   Join a room\n"
        "/leave                      Leave current room\n"
        "/passkey <newkey>           Set/change room passkey (admin only)\n"
        "/passkey                    Remove passkey (admin only)\n"
        "/quit                       Disconnect\n"
        "<message>                   Send message to current room\n"
        "────────────────────────────────────────────\n");
}

// ─────────────────────────────────────────────
// Utilities
// ─────────────────────────────────────────────
void Server::broadcast_to_room(const std::string& room, const std::string& msg, int sender_fd) {
    // Caller must hold mtx
    if (!rooms.count(room)) return;
    for (int mfd : rooms[room].members) {
        if (sender_fd == -1 || mfd != sender_fd || sender_fd == -1)
            send(mfd, msg.c_str(), msg.size(), MSG_NOSIGNAL);
    }
}

void Server::send_to(int fd, const std::string& msg) {
    send(fd, msg.c_str(), msg.size(), MSG_NOSIGNAL);
}

void Server::remove_client(int fd) {
    std::lock_guard<std::mutex> lk(mtx);
    std::string room = clients[fd].current_room;
    std::string user = clients[fd].username;

    if (!room.empty()) {
        rooms[room].members.erase(fd);
        broadcast_to_room(room, "[-] " + user + " disconnected.\n", fd);
    }

    clients.erase(fd);
    close(fd);
    std::cout << "[Server] Client fd=" << fd << " (" << user << ") disconnected.\n";
}
