#include "client/MessengerClient.hpp"
#include "server/Server.hpp"
#include "transport/ZmqMessageChannel.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
#include <pthread.h>
#include <stdexcept>
#include <string>
#include <unistd.h>

namespace {
TransportMessage receive(MessengerClient& client) {
    TransportMessage message;
    if (!client.receive(message, 5000)) throw std::runtime_error("receive timed out");
    return message;
}
void request(MessengerClient& client, MessageType type, std::vector<std::string> fields, ResponseStatus expected) {
    auto id = client.request(type, fields);
    auto response = receive(client);
    if (response.requestId != id || response.status != expected) throw std::runtime_error("unexpected response");
}
void verifyEvent(MessengerClient& client, MessageType type, const std::vector<std::string>& expected) {
    auto event = receive(client);
    if (event.requestId != 0 || event.type != type || event.status != ResponseStatus::Event) throw std::runtime_error("invalid event");
    BinaryReader reader(event.payload);
    for (const auto& value : expected) if (reader.readString() != value) throw std::runtime_error("invalid event payload");
    if (reader.remaining()) throw std::runtime_error("extra event payload");
}
struct Concurrent { std::string endpoint; int number; bool ok = false; };
void* parallel(void* argument) {
    auto* test = static_cast<Concurrent*>(argument);
    try {
        MessengerClient client(test->endpoint);
        request(client, MessageType::Login, {"parallel" + std::to_string(test->number)}, ResponseStatus::Ok);
        for (int i = 0; i < 30; ++i)
            request(client, MessageType::SendPrivateMessage, {"alice", std::to_string(i)}, ResponseStatus::Ok);
        request(client, MessageType::Logout, {}, ResponseStatus::Ok);
        test->ok = true;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; }
    return nullptr;
}
}
int main() {
    try {
        zmq::context_t context(1);
        ZmqMessageChannel left(context, zmq::socket_type::pair), right(context, zmq::socket_type::pair);
        left.bind("inproc://channel-test"); right.connect("inproc://channel-test");
        MultipartMessage frames{{1, 2}, {}, {3}};
        assert(left.send(frames));
        MultipartMessage received;
        assert(right.receive(received) && received == frames);
        assert(right.send(frames));
        assert(left.receive(received) && received == frames);
        const std::string endpoint = "tcp://127.0.0.1:" + std::to_string(30000 + getpid() % 20000);
        Server server(endpoint, 4);
        server.start();
        MessengerClient alice(endpoint), bob(endpoint), eve(endpoint), duplicate(endpoint);
        request(alice, MessageType::Login, {"alice"}, ResponseStatus::Ok);
        request(bob, MessageType::Login, {"bob"}, ResponseStatus::Ok);
        request(eve, MessageType::Login, {"eve"}, ResponseStatus::Ok);
        request(duplicate, MessageType::Login, {"alice"}, ResponseStatus::Error);
        request(alice, MessageType::SendPrivateMessage, {"bob", "hello"}, ResponseStatus::Ok);
        verifyEvent(bob, MessageType::PrivateMessage, {"alice", "hello"});
        request(alice, MessageType::CreateGroup, {"team"}, ResponseStatus::Ok);
        request(alice, MessageType::AddGroupMember, {"team", "bob"}, ResponseStatus::Ok);
        request(eve, MessageType::SendGroupMessage, {"team", "bad"}, ResponseStatus::Error);
        request(alice, MessageType::SendGroupMessage, {"team", "hello team"}, ResponseStatus::Ok);
        verifyEvent(bob, MessageType::GroupMessage, {"alice", "team", "hello team"});
        Concurrent tests[4]; pthread_t threads[4];
        for (int i = 0; i < 4; ++i) {
            tests[i].endpoint = endpoint; tests[i].number = i;
            int error = pthread_create(&threads[i], nullptr, parallel, &tests[i]);
            if (error) throw std::runtime_error("pthread_create failed");
        }
        for (auto& thread : threads) if (pthread_join(thread, nullptr)) throw std::runtime_error("pthread_join failed");
        for (const auto& test : tests) if (!test.ok) throw std::runtime_error("parallel request failed");
        for (int i = 0; i < 120; ++i) {
            auto event = receive(alice);
            if (event.type != MessageType::PrivateMessage || event.status != ResponseStatus::Event) throw std::runtime_error("missing parallel event");
        }
        ZmqMessageChannel malformed(context, zmq::socket_type::dealer);
        malformed.connect(endpoint);
        assert(malformed.send({{1, 2}}));
        zmq::pollitem_t malformedPoll{malformed.socket().handle(), 0, ZMQ_POLLIN, 0};
        if (zmq::poll(&malformedPoll, 1, std::chrono::milliseconds(5000)) == 0) throw std::runtime_error("malformed packet timeout");
        MultipartMessage malformedReply;
        assert(malformed.receive(malformedReply));
        if (malformedReply.size() != 1 || deserializeMessage(malformedReply[0]).status != ResponseStatus::Error)
            throw std::runtime_error("malformed packet accepted");
        request(alice, MessageType::Logout, {}, ResponseStatus::Ok);
        request(bob, MessageType::Logout, {}, ResponseStatus::Ok);
        request(eve, MessageType::Logout, {}, ResponseStatus::Ok);
        server.stop(); server.wait();
        if (server.failed()) throw std::runtime_error("server failed");
        std::cout << "integration passed\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
