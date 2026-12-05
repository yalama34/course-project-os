#pragma once

#include <pthread.h>
#include <map>
#include <set>
#include <string>
#include <vector>

struct StateResult {
    bool ok = false;
    std::string message;
    std::string sender;
    std::vector<std::string> routes;
};

class ServerState {
public:
    ServerState();
    ~ServerState();
    ServerState(const ServerState&) = delete;
    ServerState& operator=(const ServerState&) = delete;
    StateResult login(const std::string& route, const std::string& nickname);
    StateResult logout(const std::string& route);
    StateResult privateRecipients(const std::string& route, const std::string& target);
    StateResult createGroup(const std::string& route, const std::string& group);
    StateResult addMember(const std::string& route, const std::string& group, const std::string& nickname);
    StateResult groupRecipients(const std::string& route, const std::string& group);

private:
    pthread_mutex_t mutex_;
    std::map<std::string, std::string> routesByNick_;
    std::map<std::string, std::string> nicksByRoute_;
    std::map<std::string, std::set<std::string>> groups_;
};
