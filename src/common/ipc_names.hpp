#pragma once
#include <cstdio>
#include <string>
#include <sys/ipc.h>
#include <unistd.h>

// Nazwy zasobow sa osobne dla kazdego uzytkownika (wspolny serwer).
inline std::string lock_path() {
    return "/tmp/mrowisko_" + std::to_string(getuid()) + ".lock";
}
inline std::string socket_path() {
    return "/tmp/mrowisko_" + std::to_string(getuid()) + ".sock";
}
// Klucz IPC z ftok() na podstawie pliku blokady
inline key_t ipc_key(int id) {
    key_t key = ftok(lock_path().c_str(), id);
    if (key == -1) {
        perror("ftok");
    }
    return key;
}
