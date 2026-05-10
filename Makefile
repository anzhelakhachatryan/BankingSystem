CXX = g++
CXXFLAGS = -std=c++17 -pthread

all: shm_init server tcp_client deinit

shm_init: shm_init.cpp
	$(CXX) $(CXXFLAGS) $< -o $@

server: server.cpp thread_pool.cpp
	$(CXX) $(CXXFLAGS) server.cpp thread_pool.cpp -o server

tcp_client: tcp_client.cpp
	$(CXX) $(CXXFLAGS) $< -o $@

deinit: deinit.cpp
	$(CXX) $(CXXFLAGS) $< -o $@

clean:
	rm -f shm_init server tcp_client deinit
