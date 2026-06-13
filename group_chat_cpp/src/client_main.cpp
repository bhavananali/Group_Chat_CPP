#include "../include/client.h"

int main(int argc, char* argv[]) {
    std::string host = (argc > 1) ? argv[1] : "127.0.0.1";
    int         port = (argc > 2) ? std::stoi(argv[2]) : 8080;

    ChatClient client(host, port);
    client.run();
    return 0;
}
