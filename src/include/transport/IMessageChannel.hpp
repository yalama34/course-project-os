#pragma once

#include <cstdint>
#include <string>
#include <vector>

using MessageFrame = std::vector<std::uint8_t>;
using MultipartMessage = std::vector<MessageFrame>;

class IMessageChannel {
public:
    virtual ~IMessageChannel() = default;
    virtual void bind(const std::string& address) = 0;
    virtual void connect(const std::string& address) = 0;
    virtual bool send(const MultipartMessage& message, bool nonBlocking = false) = 0;
    virtual bool receive(MultipartMessage& message, bool nonBlocking = false) = 0;
};
