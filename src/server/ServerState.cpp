#include "server/ServerState.hpp"
#include <stdexcept>
#include <system_error>

namespace {
class Lock {
public:
    explicit Lock(pthread_mutex_t& mutex) : mutex_(mutex) {
        int result = pthread_mutex_lock(&mutex_);
        if (result != 0) throw std::system_error(result, std::generic_category(), "pthread_mutex_lock");
    }
    ~Lock() { if (pthread_mutex_unlock(&mutex_) != 0) std::terminate(); }
private:
    pthread_mutex_t& mutex_;
};
StateResult failure(const std::string& message) { return {false, message, {}, {}}; }
StateResult success() { return {true, "ok", {}, {}}; }
}

ServerState::ServerState() {
    int result = pthread_mutex_init(&mutex_, nullptr);
    if (result != 0) throw std::system_error(result, std::generic_category(), "pthread_mutex_init");
}
ServerState::~ServerState() { if (pthread_mutex_destroy(&mutex_) != 0) std::terminate(); }

StateResult ServerState::login(const std::string& route, const std::string& nickname) {
    Lock lock(mutex_);
    if (nickname.empty()) return failure("empty nickname");
    if (nicksByRoute_.count(route)) return failure("already logged in");
    if (routesByNick_.count(nickname)) return failure("nickname already in use");
    routesByNick_[nickname] = route;
    nicksByRoute_[route] = nickname;
    return success();
}
StateResult ServerState::logout(const std::string& route) {
    Lock lock(mutex_);
    auto user = nicksByRoute_.find(route);
    if (user == nicksByRoute_.end()) return failure("not logged in");
    routesByNick_.erase(user->second);
    nicksByRoute_.erase(user);
    return success();
}
StateResult ServerState::privateRecipients(const std::string& route, const std::string& target) {
    Lock lock(mutex_);
    auto sender = nicksByRoute_.find(route);
    if (sender == nicksByRoute_.end()) return failure("not logged in");
    auto recipient = routesByNick_.find(target);
    if (recipient == routesByNick_.end()) return failure("user not connected");
    return {true, "ok", sender->second, {recipient->second}};
}
StateResult ServerState::createGroup(const std::string& route, const std::string& group) {
    Lock lock(mutex_);
    auto sender = nicksByRoute_.find(route);
    if (sender == nicksByRoute_.end()) return failure("not logged in");
    if (group.empty()) return failure("empty group name");
    if (groups_.count(group)) return failure("group already exists");
    groups_[group].insert(sender->second);
    return success();
}
StateResult ServerState::addMember(const std::string& route, const std::string& group, const std::string& nickname) {
    Lock lock(mutex_);
    auto sender = nicksByRoute_.find(route);
    if (sender == nicksByRoute_.end()) return failure("not logged in");
    auto chat = groups_.find(group);
    if (chat == groups_.end()) return failure("group not found");
    if (!chat->second.count(sender->second)) return failure("not a group member");
    if (!routesByNick_.count(nickname)) return failure("user not connected");
    if (!chat->second.insert(nickname).second) return failure("already a member");
    return success();
}
StateResult ServerState::groupRecipients(const std::string& route, const std::string& group) {
    Lock lock(mutex_);
    auto sender = nicksByRoute_.find(route);
    if (sender == nicksByRoute_.end()) return failure("not logged in");
    auto chat = groups_.find(group);
    if (chat == groups_.end()) return failure("group not found");
    if (!chat->second.count(sender->second)) return failure("not a group member");
    StateResult result{true, "ok", sender->second, {}};
    for (const auto& member : chat->second) {
        auto connected = routesByNick_.find(member);
        if (connected != routesByNick_.end() && member != sender->second) result.routes.push_back(connected->second);
    }
    return result;
}
