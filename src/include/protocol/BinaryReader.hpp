#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

class BinaryReader {
public:
    explicit BinaryReader(const std::vector<std::uint8_t>& data) : data_(data) {}

    template<typename T> T readNumber() {
        static_assert(std::is_integral<T>::value && std::is_unsigned<T>::value,
                      "unsigned integer required");
        if (remaining() < sizeof(T)) throw std::runtime_error("truncated number");
        T value = 0;
        for (std::size_t i = 0; i < sizeof(T); ++i)
            value = static_cast<T>((value << 8) | data_[position_++]);
        return value;
    }

    std::string readString() {
        const auto size = readNumber<std::uint32_t>();
        if (size > remaining()) throw std::runtime_error("truncated string");
        auto first = data_.begin() + position_;
        position_ += size;
        return std::string(first, first + size);
    }

    std::size_t remaining() const { return data_.size() - position_; }

private:
    const std::vector<std::uint8_t>& data_;
    std::size_t position_ = 0;
};
