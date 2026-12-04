#include <iostream>
#include <string>
#include <vector>

#include <cerrno>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <climits>
#include <csignal> //sigusr
#include <ctime>

#include <unistd.h>
#include <poll.h>

#include <sys/types.h>
#include <sys/wait.h>
#include <sys/ipc.h>
#include <sys/shm.h>

#include "../common/error_handler/error_handler.hpp" //obsluga bledow
#include "../common/shared_memory/shared_memory.hpp" // klucze do pamieci wspoldzielonej
#include "ant_queen.hpp"


//obsluga sygnalow SIGUSR1 i SIGUSR2
void sig_handler1(int){running = 0;}
void sig_handler2(int){close_simulation = 1;}

EggData egg_incubator(int x) {
    EggData egg;
    egg.id = x;
    egg.is_active = true;
    clock_gettime(CLOCK_MONOTONIC, &egg.birth_time);
    return egg;
}




pid_t Ant_born(int i, int antWriteFd, pid_t pgid) {
    pid_t pid = fork();

    //obsluga bledu
    if (pid == -1) {
        Error(ErrorType::ERROR_FORK, ErrorSource::SOURCE_ANT_QUEEN, 
        "blad utworzenia procesu ant",errno);
        return -1;
    }

    if (pid == 0) {
        // dolaczenie do grupy mrowek po stronie dziecka (setpgid z rodzica
        // moze sie nie udac, jesli dziecko zdazylo juz zrobic exec)
        setpgid(0, pgid);

        //obsluga bledu
        if (dup2(antWriteFd, STDOUT_FILENO) == -1) {
            Error(ErrorType::ERROR_DUP2, ErrorSource::SOURCE_ANT_QUEEN, 
            "Blad przekierowania STDOUT do potoku Ant", errno);
            _exit(static_cast<int>(ErrorType::ERROR_DUP2));
        }

        close(antWriteFd);

        std::string antId = std::to_string(i);
        std::string antPath = ExeDir() + "/ant";

        // ant wymaga 2 argumentow: <id> <fd socketu do tunnel>.
        // Mrowki z jajek nie maja socketu, wiec dostaja "-1".
        execl(antPath.c_str(),
              "ant",
              antId.c_str(),
              "-1",
              static_cast<char*>(nullptr));

        //obsluga bledu
        Error(ErrorType::ERROR_EXEC, ErrorSource::SOURCE_ANT_QUEEN,
        "Blad uruchomienia programu Ant", errno);
        _exit(static_cast<int>(ErrorType::ERROR_EXEC));
    }

    return pid;
}

bool egg_ready(EggData egg, int incubation_time) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) {
        Error(
            ErrorType::ERROR_CLOCK,
            ErrorSource::SOURCE_ANT_QUEEN,
            "Blad funkcji czasu dla jajek",
            errno
        );
        return false;
    }
    time_t elapsed = now.tv_sec - egg.birth_time.tv_sec;
    return elapsed >= incubation_time;
}





void send_to_anthill(int fd, const char* text) {
    size_t len = strlen(text);
    size_t sent = 0;

    while (sent < len) {
        ssize_t bytes = write(fd, text + sent, len - sent);

        if (bytes > 0) {
            sent += bytes;
        }
        else if (bytes == -1 && errno == EINTR) {
            continue;
        }
        else {
            Error(ErrorType::ERROR_WRITE, ErrorSource::SOURCE_ANT_QUEEN,
                "Blad wysylania danych do main", bytes == -1 ? errno : 0);
            return;
        }
    }
}


// Zwraca katalog, w ktorym lezy uruchomiony program
std::string ExeDir() {
    char path[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", path, sizeof(path) - 1);

    //obsluga bledu
    if (len == -1) {
        Error(ErrorType::ERROR_READ, ErrorSource::SOURCE_ANT_QUEEN, 
        "Blad odczytu sciezki programu", errno);
        return ".";
    }
    path[len] = '\0';

    std::string s(path);
    return s.substr(0, s.find_last_of('/'));
}