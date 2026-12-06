#include "client/MessengerClient.hpp"
#include <cerrno>
#include <chrono>
#include <iostream>
#include <sstream>
#include <string>
#include <system_error>
#include <unistd.h>

namespace {
void display(const TransportMessage& message) {
    try {
        BinaryReader reader(message.payload);
        if (message.status == ResponseStatus::Event) {
            auto sender = reader.readString();
            if (message.type == MessageType::GroupMessage) {
                auto group = reader.readString();
                std::cout << "[" << group << "] " << sender << ": " << reader.readString() << '\n';
            } else if (message.type == MessageType::PrivateMessage) {
                std::cout << "[private] " << sender << ": " << reader.readString() << '\n';
            }
        } else {
            std::cout << "[" << message.requestId << "] " << (message.status == ResponseStatus::Ok ? "OK: " : "Error: ") << reader.readString() << '\n';
        }
        std::cout.flush();
    } catch (const std::exception& error) { std::cerr << "Invalid response: " << error.what() << '\n'; }
}
void help() {
    std::cout << "/login <nick>\n/msg <nick> <text>\n/create_group <group>\n/add_member <group> <nick>\n/group_msg <group> <text>\n/help\n/exit\n";
}
bool command(MessengerClient& client, const std::string& line, std::uint64_t& logoutId) {
    std::istringstream input(line);
    std::string op, first, second;
    input >> op;
    if (op == "/exit") { logoutId = client.request(MessageType::Logout); return false; }
    if (op == "/help") { help(); return true; }
    input >> first;
    if (op == "/login" && !first.empty()) client.request(MessageType::Login, {first});
    else if (op == "/create_group" && !first.empty()) client.request(MessageType::CreateGroup, {first});
    else if (op == "/add_member" && (input >> second) && !first.empty()) client.request(MessageType::AddGroupMember, {first, second});
    else if ((op == "/msg" || op == "/group_msg") && !first.empty()) {
        std::getline(input >> std::ws, second);
        if (second.empty()) help();
        else client.request(op == "/msg" ? MessageType::SendPrivateMessage : MessageType::SendGroupMessage, {first, second});
    } else help();
    return true;
}
}
int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::invalid_argument("usage: client <tcp-endpoint>");
        MessengerClient client(argv[1]);
        help();
        std::string pending;
        bool running = true;
        std::uint64_t logoutId = 0;
        while (running) {
            zmq::pollitem_t items[] = {{client.socket().handle(), 0, ZMQ_POLLIN, 0}, {nullptr, STDIN_FILENO, ZMQ_POLLIN, 0}};
            zmq::poll(items, 2, std::chrono::milliseconds(-1));
            if (items[0].revents & ZMQ_POLLIN) {
                TransportMessage message;
                if (client.receive(message, 0)) display(message);
            }
            if (items[1].revents & (ZMQ_POLLIN | ZMQ_POLLERR)) {
                char buffer[1024];
                auto size = read(STDIN_FILENO, buffer, sizeof(buffer));
                if (size < 0) { if (errno == EINTR) continue; throw std::system_error(errno, std::generic_category(), "read stdin"); }
                if (size == 0) { logoutId = client.request(MessageType::Logout); break; }
                pending.append(buffer, static_cast<std::size_t>(size));
                std::size_t end;
                while (running && (end = pending.find('\n')) != std::string::npos) {
                    std::string line = pending.substr(0, end);
                    pending.erase(0, end + 1);
                    running = command(client, line, logoutId);
                }
            }
        }
        for (int i = 0; i < 10 && logoutId != 0; ++i) {
            TransportMessage response;
            if (client.receive(response, 100)) { display(response); if (response.requestId == logoutId) break; }
        }
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
