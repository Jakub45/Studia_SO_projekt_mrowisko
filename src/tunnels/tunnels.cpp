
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

#include "../common/error_handler/error_handler.hpp"
#include "../common/shared_memory/shared_memory.hpp"

#include "tunnels.hpp"

using namespace std;

volatile sig_atomic_t running = 1;

// --------------------------------------------------
// MAIN
// --------------------------------------------------

int main(int argc, char* argv[]) {

    if (argc < 3) {

        cerr << "Uzycie: tunnel sem_food id:pid:fd ...\n";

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

    sigaction(SIGUSR1, &sig1, nullptr);
    sigaction(SIGUSR2, &sig2, nullptr);

    // --------------------------------------------------
    // SEMAFOR
    // --------------------------------------------------

    sem_food = atoi(argv[1]);

    // --------------------------------------------------
    // PAMIEC WSPOLDZIELONA
    // --------------------------------------------------

    init_share_mem(&food, 0, SHM_FOOD);

    // --------------------------------------------------
    // ODCZYT DESKRYPTOROW MROWEK
    // --------------------------------------------------

    vector<AntConnection> ants;

    for (int i = 2; i < argc; i++) {

        int id;
        int fd;
        pid_t pid;

        if (sscanf(
            argv[i],
            "%d:%d:%d",
            &id,
            &pid,
            &fd
        ) != 3) {

            cerr << "Niepoprawny argument Ant: "
                 << argv[i] << '\n';

            continue;
        }

        ants.push_back({id, pid, fd});
    }

    cout << "TUNNEL: Uruchomiono proces Tunnel. "
         << "Liczba mrowek: "
         << ants.size() << '\n' << flush;

    // --------------------------------------------------
    // POLL
    // --------------------------------------------------

    vector<pollfd> pollfds;

    for (const auto& ant : ants) {

        pollfd pfd{};

        pfd.fd = ant.fd;
        pfd.events = POLLIN;

        pollfds.push_back(pfd);
    }

    // --------------------------------------------------
    // GLOWNA PETLA
    // --------------------------------------------------

    while (running) {

        int result = poll(
            pollfds.data(),
            pollfds.size(),
            1000
        );

        if (result == -1) {

            if (errno == EINTR) {
                continue;
            }

            perror("poll");

            break;
        }

        if (result == 0) {
            continue;
        }

        for (size_t i = 0; i < pollfds.size(); i++) {

            if (pollfds[i].revents & POLLIN) {

                char buffer[256];

                ssize_t bytesRead = recv(
                    pollfds[i].fd,
                    buffer,
                    sizeof(buffer),
                    0
                );

                if (bytesRead <= 0) {

                    close(pollfds[i].fd);

                    pollfds[i].fd = -1;

                    continue;
                }

                MessageFromAnt(
                    pollfds[i].fd,
                    ants[i].id,
                    buffer,
                    bytesRead
                );
            }

            if (pollfds[i].revents & (
                POLLHUP | POLLERR | POLLNVAL
            )) {

                if (pollfds[i].fd != -1) {

                    close(pollfds[i].fd);

                    pollfds[i].fd = -1;
                }
            }
        }

        // Usuwanie zakonczonych polaczen.
        for (size_t i = 0; i < pollfds.size(); i++) {

            if (pollfds[i].fd == -1) {

                ants.erase(ants.begin() + i);
                pollfds.erase(pollfds.begin() + i);

                i--;
            }
        }

        if (ants.empty()) {
            break;
        }
    }

    // --------------------------------------------------
    // SPRZATANIE
    // --------------------------------------------------

    for (auto& pfd : pollfds) {

        if (pfd.fd != -1) {
            close(pfd.fd);
        }
    }

    shmdt(food);

    cout << "TUNNEL: Zakonczenie procesu\n" << flush;

    return 0;
}
