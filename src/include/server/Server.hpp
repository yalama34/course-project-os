#pragma once

#include "nodes/RequestReceiver.hpp"
#include "nodes/Worker.hpp"
#include "server/ServerState.hpp"
#include <atomic>
#include <memory>
#include <pthread.h>
#include <string>
#include <vector>
#include <zmq.hpp>

class Server {
public:
    Server(std::string endpoint, std::size_t workerCount);
    ~Server();
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;
    void start();
    void stop();
    void wait();
    bool failed() const { return failed_.load(); }
private:
    struct ThreadData { Server* server; INode* node; };
    static void* threadEntry(void* data);
    zmq::context_t context_{1};
    ServerState state_;
    RequestReceiver receiver_;
    std::vector<std::unique_ptr<Worker>> workers_;
    std::vector<ThreadData> threadData_;
    std::vector<pthread_t> threads_;
    std::atomic<bool> failed_{false};
    bool started_ = false;
};
