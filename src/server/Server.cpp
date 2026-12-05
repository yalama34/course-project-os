#include "server/Server.hpp"
#include <iostream>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace { constexpr const char* backend = "inproc://messenger-workers"; }

Server::Server(std::string endpoint, std::size_t workerCount)
    : receiver_(context_, std::move(endpoint), backend) {
    if (workerCount == 0) throw std::invalid_argument("worker count must be positive");
    workers_.reserve(workerCount);
    for (std::size_t i = 0; i < workerCount; ++i)
        workers_.push_back(std::make_unique<Worker>(context_, state_, backend));
    threadData_.reserve(workerCount + 1);
    threadData_.push_back({this, &receiver_});
    for (auto& worker : workers_) threadData_.push_back({this, worker.get()});
    threads_.reserve(workerCount + 1);
}
Server::~Server() {
    stop();
    try { wait(); } catch (...) { std::terminate(); }
}
void* Server::threadEntry(void* argument) {
    auto* data = static_cast<ThreadData*>(argument);
    try { data->node->run(); }
    catch (const std::exception& error) {
        std::cerr << "Server thread: " << error.what() << '\n';
        data->server->failed_.store(true);
        data->server->stop();
    } catch (...) {
        std::cerr << "Server thread: unknown error\n";
        data->server->failed_.store(true);
        data->server->stop();
    }
    return nullptr;
}
void Server::start() {
    if (started_) throw std::logic_error("server already started");
    started_ = true;
    for (auto& data : threadData_) {
        pthread_t thread;
        int result = pthread_create(&thread, nullptr, &Server::threadEntry, &data);
        if (result != 0) {
            stop();
            wait();
            throw std::system_error(result, std::generic_category(), "pthread_create");
        }
        threads_.push_back(thread);
    }
}
void Server::stop() {
    receiver_.stop();
    for (auto& worker : workers_) worker->stop();
}
void Server::wait() {
    int firstError = 0;
    for (auto thread : threads_) {
        int result = pthread_join(thread, nullptr);
        if (result != 0 && firstError == 0) firstError = result;
    }
    threads_.clear();
    if (firstError != 0) throw std::system_error(firstError, std::generic_category(), "pthread_join");
}
