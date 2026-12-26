#pragma once
#include <cstddef>
#include <cstring>
#include <sys/socket.h>
#include <sys/un.h>

// Adres gniazda tunelu (abstrakcyjny, nie tworzy pliku na dysku)
inline socklen_t tunnel_address(sockaddr_un& address) {
    const char name[] = "mrowisko_tunnel";
    std::memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    std::memcpy(address.sun_path + 1, name, sizeof(name) - 1);
    return offsetof(sockaddr_un, sun_path) + sizeof(name);
}
