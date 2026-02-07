#include "read.hpp"
#include "write.hpp"

int16_t readShort(std::istream& stream) {
    return readFixedValue<int16_t>(stream);
}

int64_t readLong(std::istream& stream) {
    return readFixedValue<int64_t>(stream);
}

int32_t readVarInt(std::istream& stream) {
    return readVarValue<int32_t>(stream);
}

std::string readString(std::istream& stream) {
    int32_t length = readVarInt(stream);
    
    if (length <= 0) {
        return "";
    }
    
    if (length > 32767) {
        throw std::runtime_error("String too large: " + std::to_string(length));
    }

    std::string result;
    result.resize(length);
    
    stream.read(&result[0], length);

    if (stream.gcount() != length) {
        throw std::runtime_error("Can't read full string");
    }
    
    return result;
}

size_t writeLong(std::vector<uint8_t>& buffer, int64_t value) {
    return writeFixedValue<int64_t>(buffer, value);
}

size_t writeVarInt(std::vector<uint8_t>& buffer, int32_t value) {
    return writeVarValue<int32_t>(buffer, value);
}

size_t writeString(std::vector<uint8_t>& buffer, const std::string& str) {
    size_t start_size = buffer.size();

    writeVarInt(buffer, static_cast<int32_t>(str.length()));

    buffer.insert(buffer.end(), str.begin(), str.end());
    
    return buffer.size() - start_size;
}
