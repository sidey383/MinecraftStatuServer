#pragma once
#include <vector>
#include <string>

template<typename T>
size_t writeFixedValue(std::vector<uint8_t>& buffer, T value) {
    size_t i = sizeof(T);
    do {
        i--;
        buffer.push_back(static_cast<uint8_t>((value >> (i * 8)) & 0xFF));
    } while(i > 0);
    return sizeof(T);
}

template<typename T>
size_t writeVarValue(std::vector<uint8_t>& buffer, T value) {
    size_t start_size = buffer.size();
    
    do {
        uint8_t byte = value & 0x7F;
        value >>= 7;
        
        if (value != 0) {
            byte |= 0x80;
        }
        
        buffer.push_back(byte);
    } while (value != 0);
    
    return buffer.size() - start_size;
}

size_t writeLong(std::vector<uint8_t>& buffer, int64_t value);

size_t writeVarInt(std::vector<uint8_t>& buffer, int32_t value);

size_t writeString(std::vector<uint8_t>& buffer, const std::string& str);
