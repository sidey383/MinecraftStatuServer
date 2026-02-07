#pragma once
#include <iostream>
#include <string>

constexpr uint8_t SEGMENT_BITS = 0x7F;
constexpr uint8_t CONTINUE_BIT = 0x80;

template<typename T>
T readVarValue(std::istream& stream) {
    const size_t size = sizeof(T) * 8 / 7;
    T value = 0;
    uint32_t position = 0;

    for (size_t i = 0; i < size; i++) {
        uint8_t currentByte = stream.get();
        if (stream.eof()) {
            throw std::runtime_error("Unexpected data end");
        }
        value |= (currentByte & SEGMENT_BITS) << position;
    

        if ((currentByte & CONTINUE_BIT) == 0) break;
        
        position+=7;
    }
    
    return value;
}

template<typename T>
T readFixedValue(std::istream& stream) {
    T value = 0;
    uint32_t position = (sizeof(T) - 1) * 8;

    for (size_t i = 0; i < sizeof(T); i++) {
        uint8_t currentByte = stream.get();
        if (stream.eof()) {
            throw std::runtime_error("Unexpected data end");
        }
        value |= currentByte << position;
        position-=8;
    }
    
    return value;
}

int16_t readShort(std::istream& stream);

int64_t readLong(std::istream& stream);

int32_t readVarInt(std::istream& stream);

std::string readString(std::istream& stream);
