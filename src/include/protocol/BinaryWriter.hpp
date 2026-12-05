#pragma once

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

class BinaryWriter {
public:
    template<typename T> void writeNumber(T value) {
        static_assert(std::is_integral<T>::value && std::is_unsigned<T>::value,
                      "unsigned integer required");
        for (std::size_t i = sizeof(T); i > 0; --i)
            data_.push_back(static_cast<std::uint8_t>(value >> ((i - 1) * 8)));
    }

    void writeString(const std::string& value) {
        if (value.size() > std::numeric_limits<std::uint32_t>::max())
            throw std::length_error("string too long");
        writeNumber<std::uint32_t>(static_cast<std::uint32_t>(value.size()));
        data_.insert(data_.end(), value.begin(), value.end());
    }

    const std::vector<std::uint8_t>& data() const { return data_; }

private:
    std::vector<std::uint8_t> data_;
};
