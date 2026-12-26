#pragma once
#include <cstring>
#include <sys/socket.h>
#include <sys/un.h>
#include "ipc_names.hpp"

// Adres gniazda tunelu (gniazdo AF_UNIX w /tmp)
inline socklen_t tunnel_address(sockaddr_un& address) {
    std::memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    std::strncpy(address.sun_path, socket_path().c_str(), sizeof(address.sun_path) - 1);
    return sizeof(address);
}
