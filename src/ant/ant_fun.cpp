#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <chrono>
#include <time.h>

#include <sys/socket.h>
#include <poll.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>

#include "../common/error_handler/error_handler.hpp" // obsluga bledow
#include "ant.hpp"
#include "../common/config.hpp"
#include "../common/tunnel_socket.hpp"
#include <signal.h> //sigusr

using namespace std;
using namespace std::this_thread;
using namespace std::chrono;


int random_generator(std::mt19937& gen, int min, int max) {
    std::uniform_int_distribution<int> dist(min, max);
    return dist(gen);
}

std::string random_ant_name(std::mt19937& gen) {
    int count = static_cast<int>(ant_names.size()); //ant_names to std::vector, sizeof() dawal 0
    int index = random_generator(gen, 0, count - 1);
    return ant_names[index];
}

int ant_foraging(std::mt19937& gen, int tunnelFd) {
    int k = random_generator(gen, 1, 100); //losowosc znalezienia
    int time = random_generator(gen, SEARCH_MIN_SEC, SEARCH_MAX_SEC); //losowosc czasu szukania
    // czekaj time sekund; SIGUSR2 przerywa poll, a zerwane polaczenie konczy mrowke
    struct pollfd pfd = {tunnelFd, POLLIN, 0};
    int result = poll(&pfd, 1, time * 1000);
    if (result > 0) {
        stop = 1;
    } else if (result == -1 && errno != EINTR) {
        Error(ErrorType::ERROR_POLL, ErrorSource::SOURCE_ANT, "poll", errno);
        stop = 1;
    }
    if (!stop){ //sprawdzenie flagi (SIGUSR2)
        if (k <= FIND_CHANCE) {
            return 1; // znaleziono pozywienie
        }
        return 0; // nie znaleziono pozywienia
    }
    return 0;
}

void sig_handler2(int sig){
    if (sig == SIGUSR2) {
        stop = 1;
    }
}



void sendMessage(int tunnelFd, const std::string& message) {

    ssize_t sent = send(
        tunnelFd,
        message.data(),
        message.size(),
        MSG_NOSIGNAL
    );

    if (sent == -1) {
        perror("send");
    }
    else if (sent != static_cast<ssize_t>(message.size())) {
        cerr << "Niepelna wiadomosc do Tunnel\n";
    }
}

std::string messageFromTunnel(char buffer[256], std::string& pending, ssize_t bytesRead) {
    std::string events;

    pending.append(buffer, bytesRead);
    std::size_t pos;

    while ((pos = pending.find('\n')) != std::string::npos) {
        std::string event = pending.substr(0, pos);
        pending.erase(0, pos + 1);

        std::string type = event.substr(0, event.find(' '));

        // --- od tunnel ---
        if (type == "GO_INSIDE") {
            //JESZCZE NIC
        }
        else if (type == "GO_OUTSIDE") {
            //JESZCZE NIC
        }
        events += event + "\n";
    }

    return events;
}



bool awaiting(int tunnelFd, Ant& ant) {
    struct pollfd pfd;
    pfd.fd = tunnelFd;
    pfd.events = POLLIN;

    while (!stop && ant.ant_idle) {
        int result = poll(&pfd, 1, 10000);

        if (result == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            return false;
        }

        if (result == 0) {
            continue;
        }
        if (pfd.revents & (POLLHUP | POLLERR | POLLNVAL)) {
            return false;
        }
        if (pfd.revents & POLLIN) {
            char buffer[256];
            ssize_t bytesRead = recv(tunnelFd, buffer, sizeof(buffer), 0);
            if (bytesRead <= 0) {
                return false;
            }
            std::string message(buffer, bytesRead);
            if (message == "GO_OUTSIDE") {
                ant.ant_idle = false;
                return true;
            }
            if (message == "TIMEOUT") {
                cout << "ANT_TIMEOUT " << ant.ant_name << '\n' << flush;
                return false;
            }
            if (message == "GO_INSIDE") {
                ant.ant_idle = true;
            }
        }
    }
    return false;
}

// Polaczenie z procesem tunnel (kazda mrowka, takze od krolowej)
int connect_tunnel() {
    int fd = socket(AF_UNIX, SOCK_SEQPACKET, 0);
    sockaddr_un address;
    socklen_t length = tunnel_address(address);

    if (fd == -1 || connect(fd, reinterpret_cast<sockaddr*>(&address), length) == -1) {
        Error(ErrorType::ERROR_SOCKET, ErrorSource::SOURCE_ANT,
              "blad polaczenia z tunnel", errno);
        return -1;
    }
    return fd;
}
