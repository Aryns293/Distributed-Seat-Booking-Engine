#pragma once
#include <asio.hpp>
#include "gateway/binary_serializer.hpp"
#include <string>

namespace seatforge {

class BookingClient {
public:
    BookingClient(const std::string& host, short port);
    bool connect();
    void disconnect();
    
    WireMessage sendRequest(const WireMessage& req);
    
private:
    asio::io_context ioContext_;
    asio::ip::tcp::socket socket_;
    std::string host_;
    short port_;
};

}
