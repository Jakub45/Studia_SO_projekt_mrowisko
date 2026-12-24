
#pragma once

#include <string>
#include <vector>
#include <csignal>
#include <sys/types.h>

struct AntConnection {
    int id;
    pid_t pid;
    int fd;
};

extern volatile sig_atomic_t running;

void sig_handler1(int sig);
void sig_handler2(int sig);

void MessageFromAnt(
    int fd,
    int ant_id,
    const char* buffer,
    ssize_t bytesRead
);

void MessageToAnt(
    int fd,
    const std::string& message
);
