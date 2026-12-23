#pragma once
#include "wal_event.hpp"
#include <string>
#include <vector>
#include <fstream>

namespace seatforge {

class Wal {
public:
    explicit Wal(const std::string& filePath);
    ~Wal();

    void append(const WalEvent& event);
    std::vector<WalEvent> readAll() const;
    void reset();

private:
    std::string filePath_;
    std::ofstream outFile_;
};

}
