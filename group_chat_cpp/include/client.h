#pragma once
#include <iostream>
#include <string>
#include <thread>
#include <atomic>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#define BUFFER_SIZE 4096

class ChatClient {
public:
    ChatClient(const std::string& host, int port);
    ~ChatClient();
    void run();

private:
    int sock_fd;
    std::string host;
    int port;
    std::atomic<bool> running;

    void receive_loop();
    void send_loop();
    bool connect_to_server();
    void print_help();
};
