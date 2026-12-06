#include "client/MessengerClient.hpp"
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iostream>
#include <memory>
#include <numeric>
#include <set>
#include <chrono>
#include <unistd.h>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {
double now() {
    timespec t{};
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) throw std::system_error(errno, std::generic_category(), "clock_gettime");
    return static_cast<double>(t.tv_sec) + static_cast<double>(t.tv_nsec) / 1e9;
}
void setupRequest(MessengerClient& client, MessageType type, const std::vector<std::string>& fields) {
    auto id = client.request(type, fields);
    TransportMessage response;
    if (!client.receive(response, 5000) || response.requestId != id || response.status != ResponseStatus::Ok)
        throw std::runtime_error("benchmark setup request failed");
}
std::size_t positive(const char* value) {
    std::string text(value); std::size_t parsed = 0;
    auto number = std::stoul(text, &parsed);
    if (parsed != text.size() || number == 0) throw std::invalid_argument("positive integer required");
    return number;
}
}
int main(int argc, char** argv) {
    try {
        if (argc != 9) throw std::invalid_argument("usage: benchmark <endpoint> <workers> <clients> <bytes> <group-members> <messages> <repeats> <csv>");
        std::string endpoint = argv[1];
        auto workers = positive(argv[2]); auto count = positive(argv[3]); auto bytes = positive(argv[4]);
        auto members = positive(argv[5]); auto messages = positive(argv[6]); auto repeats = positive(argv[7]);
        if (count < 2 || members < 2 || members > count || bytes > 1048576 || messages > 500) throw std::invalid_argument("invalid clients, group-members or message size");
        std::ofstream out(argv[8], std::ios::app);
        if (!out) throw std::runtime_error("cannot open CSV");
        if (out.tellp() == 0) out << "workers,clients,bytes,group_members,messages,repeat,seconds,requests_per_second,avg_delivery_ms,p95_delivery_ms,received,errors,undelivered\n";
        for (std::size_t repeat = 1; repeat <= repeats; ++repeat) {
            std::vector<std::unique_ptr<MessengerClient>> clients;
            for (std::size_t i = 0; i < count; ++i) {
                clients.push_back(std::make_unique<MessengerClient>(endpoint));
                setupRequest(*clients.back(), MessageType::Login, {"bench_" + std::to_string(i)});
            }
            const std::string group = "bench_group_" + std::to_string(getpid()) + "_" + std::to_string(repeat);
            setupRequest(*clients[0], MessageType::CreateGroup, {group});
            for (std::size_t i = 1; i < members; ++i)
                setupRequest(*clients[0], MessageType::AddGroupMember, {group, "bench_" + std::to_string(i)});
            std::vector<double> latencies;
            std::vector<double> sent(messages);
            std::vector<std::uint64_t> ids(messages);
            std::set<std::uint64_t> acknowledged;
            std::set<std::pair<std::size_t, std::size_t>> deliveries;
            std::size_t errors = 0, delivered = 0, processed = 0;
            const double start = now();
            for (std::size_t i = 0; i < messages; ++i) {
                const bool groupMessage = i % 2 != 0;
                const std::size_t target = 1 + (i % (count - 1));
                std::string body = std::to_string(i) + ":" + std::string(bytes, 'x');
                sent[i] = now();
                ids[i] = clients[0]->request(groupMessage ? MessageType::SendGroupMessage : MessageType::SendPrivateMessage,
                                               {groupMessage ? group : "bench_" + std::to_string(target), body});
            }
            const std::size_t expected = ((messages + 1) / 2) + (messages / 2) * (members - 1);
            const double deadline = now() + 10.0;
            std::vector<zmq::pollitem_t> pollItems;
            for (auto& client : clients) pollItems.push_back({client->socket().handle(), 0, ZMQ_POLLIN, 0});
            while ((acknowledged.size() < messages || delivered < expected) && now() < deadline) {
                zmq::poll(pollItems.data(), pollItems.size(), std::chrono::milliseconds(100));
                for (std::size_t j = 0; j < count; ++j) {
                    if (!(pollItems[j].revents & ZMQ_POLLIN)) continue;
                    TransportMessage event;
                    if (!clients[j]->receive(event, 0)) continue;
                    if (j == 0 && event.status != ResponseStatus::Event) {
                        if (std::find(ids.begin(), ids.end(), event.requestId) == ids.end() || !acknowledged.insert(event.requestId).second) { ++errors; continue; }
                        if (event.status == ResponseStatus::Ok) ++processed; else ++errors;
                    } else if (j != 0 && event.status == ResponseStatus::Event) {
                        try {
                            BinaryReader reader(event.payload);
                            auto sender = reader.readString();
                            if (event.type == MessageType::GroupMessage && reader.readString() != group) throw std::runtime_error("wrong group");
                            auto body = reader.readString();
                            auto separator = body.find(':');
                            if (separator == std::string::npos) throw std::runtime_error("invalid body");
                            auto index = std::stoul(body.substr(0, separator));
                            if (index >= messages || sender != "bench_0" || reader.remaining()) throw std::runtime_error("invalid event");
                            bool isGroup = index % 2 != 0;
                            if ((isGroup && (event.type != MessageType::GroupMessage || j >= members)) ||
                                (!isGroup && (event.type != MessageType::PrivateMessage || j != 1 + index % (count - 1))))
                                throw std::runtime_error("unexpected recipient");
                            if (deliveries.insert({index, j}).second) { latencies.push_back((now() - sent[index]) * 1000.0); ++delivered; }
                            else ++errors;
                        } catch (const std::exception&) { ++errors; }
                    } else ++errors;
                }
            }
            errors += messages - acknowledged.size();
            const double elapsed = now() - start;
            std::sort(latencies.begin(), latencies.end());
            double average = latencies.empty() ? 0 : std::accumulate(latencies.begin(), latencies.end(), 0.0) / latencies.size();
            double p95 = latencies.empty() ? 0 : latencies[static_cast<std::size_t>(std::ceil(latencies.size() * .95)) - 1];
            out << workers << ',' << count << ',' << bytes << ',' << members << ',' << messages << ',' << repeat << ',' << elapsed << ','
                << processed / elapsed << ',' << average << ',' << p95 << ',' << delivered << ',' << errors << ',' << expected - delivered << '\n';
            out.flush();
            if (!out) throw std::runtime_error("failed to write CSV");
            std::cout << "repeat " << repeat << ": " << processed / elapsed << " requests/s, delivered " << delivered << "/" << expected << '\n';
            for (auto& client : clients) setupRequest(*client, MessageType::Logout, {});
        }
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
