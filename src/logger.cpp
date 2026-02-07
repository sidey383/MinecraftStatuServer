#include "logger.hpp"

Logger& Logger::getInstance() {
    static Logger instance;
    return instance;
}

Logger::Logger() 
    : currentLevel_(LogLevel::LOG_INFO)
    , logToConsole_(true)
    , logToFile_(false) {
}

Logger::~Logger() {
    if (logFile_.is_open()) {
        logFile_.close();
    }
}

void Logger::setLogLevel(LogLevel level) {
    std::lock_guard<std::mutex> lock(logMutex_);
    currentLevel_ = level;
}

void Logger::setLogToFile(const std::string& filename) {
    std::lock_guard<std::mutex> lock(logMutex_);
    
    if (logFile_.is_open()) {
        logFile_.close();
    }

    if (filename.size() == 0) {
        return;
    }
    
    logFile_.open(filename, std::ios::app);
    if (!logFile_.is_open()) {
        std::cerr << "Failed to open log file: " << filename << std::endl;
        logToFile_ = false;
        return;
    }
    
    logToFile_ = true;
}

void Logger::setLogToConsole(bool enable) {
    std::lock_guard<std::mutex> lock(logMutex_);
    logToConsole_ = enable;
}

void Logger::debug(const std::string& message, const std::string& file, int line) {
    log(LogLevel::LOG_DEBUG, message, file, line);
}

void Logger::info(const std::string& message, const std::string& file, int line) {
    log(LogLevel::LOG_INFO, message, file, line);
}

void Logger::warning(const std::string& message, const std::string& file, int line) {
    log(LogLevel::LOG_WARNING, message, file, line);
}

void Logger::error(const std::string& message, const std::string& file, int line) {
    log(LogLevel::LOG_ERROR, message, file, line);
}

void Logger::critical(const std::string& message, const std::string& file, int line) {
    log(LogLevel::LOG_CRITICAL, message, file, line);
}

void Logger::log(LogLevel level, const std::string& message, 
                 const std::string& file, int line) {
    if (level < currentLevel_) {
        return;
    }
    
    std::lock_guard<std::mutex> lock(logMutex_);

    std::stringstream logStream;
    logStream << getCurrentTime() << " "
              << "[" << levelToString(level) << "] ";
    
    if (!file.empty() && line > 0) {
        size_t pos = file.find_last_of("/\\");
        std::string filename = (pos != std::string::npos) ? file.substr(pos + 1) : file;
        logStream << "[" << filename << ":" << line << "] ";
    }
    
    logStream << message;
    
    std::string logMessage = logStream.str();

    if (logToConsole_) {
        switch(level) {
            case LogLevel::LOG_ERROR:
            case LogLevel::LOG_CRITICAL:
                std::cerr << "\033[1;31m" << logMessage << "\033[0m" << std::endl;
                break;
            case LogLevel::LOG_WARNING:
                std::cerr << "\033[1;33m" << logMessage << "\033[0m" << std::endl;
                break;
            case LogLevel::LOG_INFO:
                std::cout << "\033[1;32m" << logMessage << "\033[0m" << std::endl;
                break;
            default:
                std::cout << logMessage << std::endl;
                break;
        }
    }

    if (logToFile_ && logFile_.is_open()) {
        logFile_ << logMessage << std::endl;
        logFile_.flush();
    }
}

std::string Logger::getCurrentTime() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << ms.count();
    return ss.str();
}

std::string Logger::levelToString(LogLevel level) {
    switch(level) {
        case LogLevel::LOG_DEBUG:    return "DEBUG";
        case LogLevel::LOG_INFO:     return "INFO";
        case LogLevel::LOG_WARNING:  return "WARNING";
        case LogLevel::LOG_ERROR:    return "ERROR";
        case LogLevel::LOG_CRITICAL: return "CRITICAL";
        default:                 return "UNKNOWN";
    }
}