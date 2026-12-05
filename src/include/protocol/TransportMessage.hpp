#pragma once

#include "protocol/BinaryReader.hpp"
#include "protocol/BinaryWriter.hpp"
#include <cstdint>
#include <stdexcept>
#include <vector>

enum class MessageType : std::uint8_t {
    Login = 1, Logout, SendPrivateMessage, CreateGroup, AddGroupMember,
    SendGroupMessage, PrivateMessage, GroupMessage
};

enum class ResponseStatus : std::uint8_t { Request = 0, Ok, Error, Event };

struct TransportMessage {
    std::uint64_t requestId = 0;
    MessageType type = MessageType::Login;
    ResponseStatus status = ResponseStatus::Request;
    std::vector<std::uint8_t> payload;
};

inline std::vector<std::uint8_t> serializeMessage(const TransportMessage& message) {
    BinaryWriter writer;
    writer.writeNumber<std::uint64_t>(message.requestId);
    writer.writeNumber<std::uint8_t>(static_cast<std::uint8_t>(message.type));
    writer.writeNumber<std::uint8_t>(static_cast<std::uint8_t>(message.status));
    auto result = writer.data();
    result.insert(result.end(), message.payload.begin(), message.payload.end());
    return result;
}

inline TransportMessage deserializeMessage(const std::vector<std::uint8_t>& bytes) {
    BinaryReader reader(bytes);
    TransportMessage message;
    message.requestId = reader.readNumber<std::uint64_t>();
    const auto type = reader.readNumber<std::uint8_t>();
    const auto status = reader.readNumber<std::uint8_t>();
    if (type < static_cast<std::uint8_t>(MessageType::Login) ||
        type > static_cast<std::uint8_t>(MessageType::GroupMessage) ||
        status > static_cast<std::uint8_t>(ResponseStatus::Event))
        throw std::runtime_error("invalid message header");
    message.type = static_cast<MessageType>(type);
    message.status = static_cast<ResponseStatus>(status);
    message.payload.assign(bytes.end() - reader.remaining(), bytes.end());
    return message;
}
