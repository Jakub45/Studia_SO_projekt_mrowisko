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
    struct timespec ts;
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





                 
// Czyta z deskryptora jedna linie (do '\n') do tablicy line.
// buffer + buf_len przechowuja niepelne dane miedzy wywolaniami.
// Zwraca: 1 = odebrano linie, 0 = EOF, -1 = blad
int read_line(int fd, char* buffer, int* buf_len, char* line, int line_size) {
    while (1) {
        // sprawdz, czy w buforze jest juz cala linia
        char* nl = (char*)memchr(buffer, '\n', *buf_len);
        if (nl != NULL) {
            int len = nl - buffer;
            if (len >= line_size) {
                len = line_size - 1;
            }
            memcpy(line, buffer, len);
            line[len] = '\0';

            // usun przetworzona linie z bufora
            int rest = *buf_len - (nl - buffer) - 1;
            memmove(buffer, nl + 1, rest);
            *buf_len = rest;
            return 1;
        }

        if (*buf_len >= MSG_BUF_SIZE) {
            *buf_len = 0;   // bufor pelny bez '\n' - odrzuc smieci
            Error(ErrorType::ERROR_BUFFER_OVERFLOW, ErrorSource::SOURCE_ANT_QUEEN, 
            "Przepelnienie bufora podczas odbierania danych. Program dalej dziala", 0);
        }

        ssize_t bytes = read(fd, buffer + *buf_len, MSG_BUF_SIZE - *buf_len);

        if (bytes > 0) {
            *buf_len += bytes;
        }
        else if (bytes == 0) {
            return 0;   // EOF
        }
        else if (errno == EINTR) {
            if (!running) {
                return -2; // przerwano odczyt przez sygnał
            }
            continue;
        }
        else {
            //obsluga bledu
            Error(ErrorType::ERROR_READ, ErrorSource::SOURCE_ANT_QUEEN, 
            "Blad odczytu danych z potoku", errno);
            return -1;
        }
    }
}

// Rozbija linie na tokeny i zamienia je na liczby przez atoi.
// Zwraca 1 jesli udalo sie odczytac wszystkie 4 wartosci, inaczej 0.
int parse_message(char* line, int* population, int* granary_volume,
                  int* food, int* max_population, int* laid_seen) {
    int* targets[5] = { population, granary_volume, food, max_population, laid_seen };

    char* token = strtok(line, " ");
    for (int i = 0; i < 5; i++) {
        if (token == NULL) {
            Error(ErrorType::ERROR_PARSE, ErrorSource::SOURCE_ANT_QUEEN,
            "Za malo wartosci w odebranym komunikacie", 0);
            return 0;
        }
        *targets[i] = atoi(token);
        token = strtok(NULL, " ");
    }
    return 1;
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


void init_share_mem(int **variable,int key){
    int shm_id = shmget(key, sizeof(int), 0666);

    if (shm_id == -1) {
        perror("shmget");
        exit(1);
    }

    *variable = (int *)shmat(shm_id, NULL, 0);

    if (*variable == (void *)-1) {
        perror("shmat");
        exit(1);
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