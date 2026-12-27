
#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <cstdio>

#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <poll.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/shm.h>

#include "../common/error_handler/error_handler.hpp"
#include "../common/shared_memory/shared_memory.hpp"

#include "tunnels.hpp"

using namespace std;

volatile sig_atomic_t running = 1;

// --------------------------------------------------
// MAIN
// --------------------------------------------------

int main(int argc, char* argv[]) {

    if (argc < 2) {

        cerr << "Uzycie: tunnel fd_gniazda\n";

        return 1;
    }

    // --------------------------------------------------
    // SYGNALY
    // --------------------------------------------------

    struct sigaction sig1{};
    struct sigaction sig2{};

    sig1.sa_handler = sig_handler1;
    sig2.sa_handler = sig_handler2;

    sigemptyset(&sig1.sa_mask);
    sigemptyset(&sig2.sa_mask);

    check(sigaction(SIGUSR1, &sig1, nullptr), ErrorSource::SOURCE_TUNNEL, "sigaction");
    check(sigaction(SIGUSR2, &sig2, nullptr), ErrorSource::SOURCE_TUNNEL, "sigaction");

    // --------------------------------------------------
    // SEMAFORY I PAMIEC WSPOLDZIELONA
    // --------------------------------------------------

    int listenFd = atoi(argv[1]);   // na to gniazdo lacza sie mrowki

    attach_semaphores();

    init_share_mem(&food, 0, SHM_FOOD);
    init_share_mem(&granary_volume, 0, SHM_GRANARY);
    init_share_mem(&granary_ants, 0, SHM_GRANARY_ANTS);
    init_share_mem(&tunnel1, 0, SHM_TUN1);
    init_share_mem(&tunnel2, 0, SHM_TUN2);
    init_share_mem(&tunnel3, 0, SHM_TUN3);

    // kazda mrowka to jeden deskryptor, domyslne 1024 moze nie wystarczyc
    struct rlimit limit;
    if (getrlimit(RLIMIT_NOFILE, &limit) == 0) {
        limit.rlim_cur = limit.rlim_max;
        check(setrlimit(RLIMIT_NOFILE, &limit), ErrorSource::SOURCE_TUNNEL, "setrlimit");
    }

    srand(time(NULL));

    vector<AntConnection> ants;

    // sygnaly sa dostarczane tylko podczas ppoll, wiec zaden nie zginie
    sigset_t blocked, waiting;
    sigemptyset(&blocked);
    sigaddset(&blocked, SIGUSR1);
    sigaddset(&blocked, SIGUSR2);
    check(sigprocmask(SIG_BLOCK, &blocked, &waiting), ErrorSource::SOURCE_TUNNEL, "sigprocmask");
    int timeout = -1;

    // --------------------------------------------------
    // GLOWNA PETLA
    // --------------------------------------------------

    while (running) {

        // pollfds[0] to gniazdo nasluchujace, dalej mrowki
        vector<pollfd> pollfds;
        pollfds.push_back({listenFd, POLLIN, 0});
        for (const auto& ant : ants) {
            pollfds.push_back({ant.fd, POLLIN, 0});
        }

        struct timespec limit_time = {timeout / 1000, (timeout % 1000) * 1000000L};
        int result = ppoll(pollfds.data(), pollfds.size(),
                           timeout < 0 ? nullptr : &limit_time, &waiting);

        if (result == -1) {
            if (errno == EINTR) {
                timeout = 0;   // main cos zmienil (sygnal): przelicz od razu
                continue;
            }
            Error(ErrorType::ERROR_POLL, ErrorSource::SOURCE_TUNNEL, "poll", errno);
            break;
        }

        // od konca, zeby usuwanie nie przesuwalo indeksow
        for (size_t i = ants.size(); i > 0; i--) {

            if (pollfds[i].revents == 0) {
                continue;
            }

            char buffer[256];
            ssize_t bytesRead = recv(ants[i - 1].fd, buffer, sizeof(buffer), 0);

            if (bytesRead <= 0) {   // mrowka zakonczyla dzialanie
                if (ants[i - 1].tunnel != -1) {   // zginela w srodku tunelu (ant_kill)
                    cout << "TUNNEL_LEFT ant " << ants[i - 1].id
                         << " T" << ants[i - 1].tunnel + 1 << '\n' << flush;
                }
                check(close(ants[i - 1].fd), ErrorSource::SOURCE_TUNNEL, "close");
                ants.erase(ants.begin() + (i - 1));
                continue;
            }

            MessageFromAnt(ants[i - 1], buffer, bytesRead);
        }

        // nowa mrowka
        if (pollfds[0].revents & POLLIN) {
            int fd = accept(listenFd, nullptr, nullptr);
            if (fd != -1) {
                ants.push_back({fd, 0, Place::OUTSIDE, -1, 0, 0, 0});
            }
            else {
                Error(ErrorType::ERROR_SOCKET, ErrorSource::SOURCE_TUNNEL, "accept", errno);
            }
        }

        MoveAnts(ants);
        Evacuate(ants);
        RemoveWaitingTooLong(ants);
        timeout = ControlTunnels(ants) ? 0 : NextTimeoutMs(ants);
    }

    // --------------------------------------------------
    // SPRZATANIE
    // --------------------------------------------------

    for (const auto& ant : ants) {
        check(close(ant.fd), ErrorSource::SOURCE_TUNNEL, "close");
    }
    check(close(listenFd), ErrorSource::SOURCE_TUNNEL, "close");

    check(shmdt(food), ErrorSource::SOURCE_TUNNEL, "shmdt");

    return 0;
}
