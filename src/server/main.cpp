#include "server/Server.hpp"
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <pthread.h>
#include <stdexcept>
#include <system_error>

int main(int argc, char** argv) {
    try {
        if (argc != 3) throw std::invalid_argument("usage: server <tcp-endpoint> <workers>");
        std::string number(argv[2]);
        std::size_t parsed = 0;
        auto count = std::stoul(number, &parsed);
        if (parsed != number.size() || count == 0 || count > 256) throw std::invalid_argument("workers must be between 1 and 256");
        sigset_t signals;
        if (sigemptyset(&signals) != 0 || sigaddset(&signals, SIGINT) != 0 || sigaddset(&signals, SIGTERM) != 0)
            throw std::system_error(errno, std::generic_category(), "signal set");
        int result = pthread_sigmask(SIG_BLOCK, &signals, nullptr);
        if (result != 0) throw std::system_error(result, std::generic_category(), "pthread_sigmask");
        Server server(argv[1], count);
        server.start();
        while (!server.failed()) {
            timespec timeout{0, 100000000};
            int signal = sigtimedwait(&signals, nullptr, &timeout);
            if (signal == SIGINT || signal == SIGTERM) break;
            if (signal < 0 && errno != EAGAIN && errno != EINTR)
                throw std::system_error(errno, std::generic_category(), "sigtimedwait");
        }
        server.stop();
        server.wait();
        return server.failed() ? 1 : 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
