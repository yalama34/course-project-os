#include "client/MessengerClient.hpp"
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iostream>
#include <memory>
#include <numeric>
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
        if (count < 2 || members < 2 || members > count || bytes > 1048576) throw std::invalid_argument("invalid clients, group-members or message size");
        std::ofstream out(argv[8], std::ios::app);
        if (!out) throw std::runtime_error("cannot open CSV");
        if (out.tellp() == 0) out << "workers,clients,bytes,group_members,messages,repeat,seconds,requests_per_second,avg_delivery_ms,p95_delivery_ms,received,errors,undelivered\n";
        for (std::size_t repeat = 1; repeat <= repeats; ++repeat) {
            std::vector<std::unique_ptr<MessengerClient>> clients;
            for (std::size_t i = 0; i < count; ++i) {
                clients.push_back(std::make_unique<MessengerClient>(endpoint));
                setupRequest(*clients.back(), MessageType::Login, {"bench_" + std::to_string(i)});
            }
            setupRequest(*clients[0], MessageType::CreateGroup, {"bench_group_" + std::to_string(repeat)});
            const std::string group = "bench_group_" + std::to_string(repeat);
            for (std::size_t i = 1; i < members; ++i)
                setupRequest(*clients[0], MessageType::AddGroupMember, {group, "bench_" + std::to_string(i)});
            std::string body(bytes, 'x');
            std::vector<double> latencies;
            std::size_t errors = 0, delivered = 0, processed = 0;
            const double start = now();
            for (std::size_t i = 0; i < messages; ++i) {
                const bool groupMessage = i % 2 != 0;
                const std::size_t target = 1 + (i % (count - 1));
                const double sent = now();
                auto id = clients[0]->request(groupMessage ? MessageType::SendGroupMessage : MessageType::SendPrivateMessage,
                                               {groupMessage ? group : "bench_" + std::to_string(target), body});
                TransportMessage response;
                if (!clients[0]->receive(response, 5000) || response.requestId != id || response.status != ResponseStatus::Ok) ++errors;
                else ++processed;
                const std::size_t first = groupMessage ? 1 : target;
                const std::size_t last = groupMessage ? members : target + 1;
                for (std::size_t j = first; j < last; ++j) {
                    TransportMessage event;
                    if (clients[j]->receive(event, 1000) && event.status == ResponseStatus::Event &&
                        event.type == (groupMessage ? MessageType::GroupMessage : MessageType::PrivateMessage)) {
                        latencies.push_back((now() - sent) * 1000.0); ++delivered;
                    }
                }
            }
            const double elapsed = now() - start;
            const std::size_t expected = ((messages + 1) / 2) + (messages / 2) * (members - 1);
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
