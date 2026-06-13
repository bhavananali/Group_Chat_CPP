#include "../include/client.h"
#include <cstring>
#include <sys/socket.h>

ChatClient::ChatClient(const std::string& host, int port)
    : host(host), port(port), sock_fd(-1), running(false) {}

ChatClient::~ChatClient() {
    running = false;
    if (sock_fd >= 0) close(sock_fd);
}

bool ChatClient::connect_to_server() {
    sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd < 0) { perror("socket"); return false; }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    inet_pton(AF_INET, host.c_str(), &addr.sin_addr);

    if (connect(sock_fd, (sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("connect"); return false;
    }
    return true;
}

void ChatClient::receive_loop() {
    char buf[BUFFER_SIZE];
    while (running) {
        memset(buf, 0, BUFFER_SIZE);
        int n = recv(sock_fd, buf, BUFFER_SIZE - 1, 0);
        if (n <= 0) {
            std::cout << "\n[!] Disconnected from server.\n";
            running = false;
            return;
        }
        std::cout << std::string(buf, n) << std::flush;
    }
}

void ChatClient::send_loop() {
    std::string line;
    while (running && std::getline(std::cin, line)) {
        if (!running) break;
        line += "\n";
        send(sock_fd, line.c_str(), line.size(), 0);
        if (line == "/quit\n") { running = false; break; }
    }
    running = false;
}

void ChatClient::run() {
    std::cout << "Connecting to " << host << ":" << port << "...\n";
    if (!connect_to_server()) { std::cerr << "Failed to connect.\n"; return; }
    std::cout << "Connected!\n\n";

    running = true;
    std::thread recv_thread(&ChatClient::receive_loop, this);
    send_loop();

    recv_thread.join();
    std::cout << "Goodbye!\n";
}
