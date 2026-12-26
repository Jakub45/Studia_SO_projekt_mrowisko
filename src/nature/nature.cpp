// Program "przyroda": wysyla sygnaly do glownego procesu mrowiska.
//   ./przyroda rozbudowa        SIGUSR1
//   ./przyroda osuniecie        SIGUSR2
//   ./przyroda zawalenie 1..3   SIGRTMIN z numerem wejscia
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include "../common/config.hpp"
#include "../common/ipc_names.hpp"

// PID mrowiska z pliku blokady (-1 = symulacja nie dziala)
static pid_t anthill_pid() {
    int fd = open(lock_path().c_str(), O_RDONLY);
    if (fd == -1) {
        perror("open");
        return -1;
    }
    pid_t pid = -1;
    if (flock(fd, LOCK_SH | LOCK_NB) == -1) {   // blokada zajeta = dziala
        char buffer[32] = {0};
        if (read(fd, buffer, sizeof(buffer) - 1) > 0) {
            pid = atoi(buffer);
        } else {
            perror("read");
        }
    }
    if (close(fd) == -1) {
        perror("close");
    }
    return pid;
}

int main(int argc, char* argv[]) {
    int signal_number = 0;
    union sigval value;
    value.sival_int = 0;

    if (argc == 2 && strcmp(argv[1], "rozbudowa") == 0) {
        signal_number = SIGUSR1;
    } else if (argc == 2 && strcmp(argv[1], "osuniecie") == 0) {
        signal_number = SIGUSR2;
    } else if (argc == 3 && strcmp(argv[1], "zawalenie") == 0) {
        char* end = nullptr;
        long number = strtol(argv[2], &end, 10);
        if (*argv[2] != '\0' && *end == '\0' && number >= 1 && number <= NUM_TUNNELS) {
            signal_number = SIGRTMIN;
            value.sival_int = static_cast<int>(number);
        }
    }
    if (signal_number == 0) {
        fprintf(stderr, "Uzycie: %s rozbudowa | osuniecie | zawalenie <1-%d>\n", argv[0], NUM_TUNNELS);
        return 1;
    }

    pid_t pid = anthill_pid();
    if (pid <= 0) {
        fprintf(stderr, "Mrowisko nie jest uruchomione\n");
        return 1;
    }
    if (sigqueue(pid, signal_number, value) == -1) {
        perror("sigqueue");
        return 1;
    }
    return 0;
}
