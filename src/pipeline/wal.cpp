#include "wal.hpp"
#include <filesystem>
#include <iostream>

namespace seatforge {

Wal::Wal(const std::string& filePath) : filePath_(filePath) {
    outFile_.open(filePath_, std::ios::binary | std::ios::app);
}

Wal::~Wal() {
    if (outFile_.is_open()) {
        outFile_.close();
    }
}

void Wal::append(const WalEvent& event) {
    outFile_.write(reinterpret_cast<const char*>(&event), sizeof(WalEvent));
    // True fsync would need platform APIs (fsync on POSIX, FlushFileBuffers on Windows).
    // std::ofstream::flush() is a portable approximation used here, which flushes the C++ buffer to OS.
    outFile_.flush(); 
}

std::vector<WalEvent> Wal::readAll() const {
    std::vector<WalEvent> events;
    std::ifstream inFile(filePath_, std::ios::binary | std::ios::ate);
    if (!inFile) {
        return events;
    }
    
    std::streamsize fileSize = inFile.tellg();
    inFile.seekg(0, std::ios::beg);
    
    // Ignore incomplete trailing bytes gracefully
    size_t numRecords = fileSize / sizeof(WalEvent);
    events.resize(numRecords);
    if (numRecords > 0) {
        inFile.read(reinterpret_cast<char*>(events.data()), numRecords * sizeof(WalEvent));
    }
    
    return events;
}

void Wal::reset() {
    if (outFile_.is_open()) {
        outFile_.close();
    }
    outFile_.open(filePath_, std::ios::binary | std::ios::trunc);
}

}
