#include "protocol/TransportMessage.hpp"
#include <cassert>
#include <iostream>
#include <stdexcept>

int main() {
    BinaryWriter writer;
    writer.writeNumber<std::uint8_t>(0xab);
    writer.writeNumber<std::uint32_t>(0x12345678);
    writer.writeNumber<std::uint64_t>(0x123456789abcdef0ULL);
    writer.writeString(std::string("x\0y", 3));
    const auto& bytes = writer.data();
    assert(bytes[0] == 0xab && bytes[1] == 0x12 && bytes[4] == 0x78 && bytes[5] == 0x12 && bytes[12] == 0xf0);
    BinaryReader reader(bytes);
    assert(reader.readNumber<std::uint8_t>() == 0xab);
    assert(reader.readNumber<std::uint32_t>() == 0x12345678);
    assert(reader.readNumber<std::uint64_t>() == 0x123456789abcdef0ULL);
    assert(reader.readString() == std::string("x\0y", 3));
    assert(reader.remaining() == 0);
    bool failed = false;
    try { reader.readNumber<std::uint8_t>(); } catch (const std::runtime_error&) { failed = true; }
    assert(failed);
    std::vector<std::uint8_t> truncated{0, 0, 0, 3, 'a'};
    BinaryReader bad(truncated);
    failed = false;
    try { bad.readString(); } catch (const std::runtime_error&) { failed = true; }
    assert(failed);
    TransportMessage message{42, MessageType::SendPrivateMessage, ResponseStatus::Request, bytes};
    auto decoded = deserializeMessage(serializeMessage(message));
    assert(decoded.requestId == 42 && decoded.type == message.type && decoded.payload == bytes);
    failed = false;
    try { deserializeMessage({0, 0}); } catch (const std::runtime_error&) { failed = true; }
    assert(failed);
    auto invalid = serializeMessage(message);
    invalid[8] = 255;
    failed = false;
    try { deserializeMessage(invalid); } catch (const std::runtime_error&) { failed = true; }
    assert(failed);
    std::cout << "serialization passed\n";
}
