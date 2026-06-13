CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -Iinclude
LDFLAGS  = -lpthread

SRC_SERVER = src/server.cpp src/server_main.cpp
SRC_CLIENT = src/client.cpp src/client_main.cpp

all: server client

server: $(SRC_SERVER) include/server.h
	$(CXX) $(CXXFLAGS) $(SRC_SERVER) -o build/server $(LDFLAGS)

client: $(SRC_CLIENT) include/client.h
	$(CXX) $(CXXFLAGS) $(SRC_CLIENT) -o build/client $(LDFLAGS)

clean:
	rm -f build/server build/client

.PHONY: all clean
