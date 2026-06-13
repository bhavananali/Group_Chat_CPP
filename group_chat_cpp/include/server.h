#pragma once
#include <iostream>
#include <string>
#include <map>
#include <set>
#include <vector>
#include <thread>
#include <mutex>
#include <netinet/in.h>
#include <unistd.h>
#include <arpa/inet.h>

#define PORT 8080
#define MAX_CLIENTS 100
#define BUFFER_SIZE 4096

struct ChatRoom {
    std::string name;
    std::string passkey;       // empty = no passkey
    std::set<int> members;     // socket fds of members
    int admin_fd;              // creator/admin socket
    std::vector<std::string> history;
};

struct Client {
    int fd;
    std::string username;
    std::string current_room;
    bool authenticated;
};

class Server {
public:
    Server();
    ~Server();
    void run();

private:
    int server_fd;
    std::map<int, Client> clients;          // fd -> Client
    std::map<std::string, ChatRoom> rooms;  // room_name -> ChatRoom
    std::mutex mtx;

    void accept_clients();
    void handle_client(int client_fd);
    void broadcast_to_room(const std::string& room, const std::string& msg, int sender_fd);
    void send_to(int fd, const std::string& msg);
    void process_command(int fd, const std::string& input);

    // Commands
    void cmd_register(int fd, const std::string& username);
    void cmd_create_room(int fd, const std::string& room, const std::string& passkey);
    void cmd_join_room(int fd, const std::string& room, const std::string& passkey);
    void cmd_leave_room(int fd);
    void cmd_list_rooms(int fd);
    void cmd_send_msg(int fd, const std::string& msg);
    void cmd_set_passkey(int fd, const std::string& passkey);
    void cmd_help(int fd);

    void remove_client(int fd);
};
