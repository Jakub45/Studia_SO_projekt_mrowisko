
#include <iostream>
#include <string>
#include <vector>
#include <cerrno>
#include <cstring>
#include <limits.h>

#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <cstdio>
#include <ctime>
#include <initializer_list>

#include <poll.h>
#include <signal.h> //sigusr
#include <sys/socket.h>
#include <fcntl.h>
#include <algorithm>
#include <sys/file.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include "../common/tunnel_socket.hpp"

#include "../common/error_handler/error_handler.hpp"
#include "../common/shared_memory/shared_memory.hpp" // klucze do pamieci wspoldzielonej
#include "main_anthill.hpp"

#include <sys/ipc.h> //do pamieci wspoldzielonej
#include <sys/shm.h> //do pamieci wspoldzielonej
#include <stdlib.h> //do pamieci wspoldzielonej



//--------------------------(funkcje)----------------------------------//

std::vector<pid_t> ant_pids;
volatile sig_atomic_t tunnel_to_close = -1;
volatile sig_atomic_t quit_signal = 0;

void sig_handler_quit(int) {   // SIGINT, SIGTERM, SIGHUP
    quit_signal = 1;
}

// Tylko jedna symulacja naraz. W pliku zapisujemy PID dla programu przyroda.
int LockInstance() {
    int fd = open(lock_path().c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    if (fd == -1) {
        perror("open");
        return -1;
    }
    if (flock(fd, LOCK_EX | LOCK_NB) == -1) {
        perror("flock (symulacja juz dziala?)");
        check(close(fd), ErrorSource::SOURCE_MAIN_ANTHILL, "close");
        return -1;
    }
    std::string pid = std::to_string(getpid()) + "\n";
    if (ftruncate(fd, 0) == -1 || write(fd, pid.c_str(), pid.size()) == -1) {
        perror("zapis pliku blokady");
    }
    return fd;
}

// SIGUSR1: rozbudowa mrowiska, najwyzej do 2*K
void sig_handler1(int){
    *granary_volume = *granary_volume * 2;
    if (*granary_volume > 2 * STARTING_VOLUME) {
        *granary_volume = 2 * STARTING_VOLUME;
    }
}
// SIGUSR2: osuniecie ziemi, zostaje polowa miejsca (minimum 1)
void sig_handler2(int) {
    *granary_volume = *granary_volume / 2;
    if (*granary_volume < 1) {
        *granary_volume = 1;
    }
}
// SIGRTMIN: zawalenie tunelu, numer w si_value (0 = dowolny)
void sig_handler_tunnel(int, siginfo_t* info, void*) {
    tunnel_to_close = info->si_value.sival_int;
}

bool close_tunnel(int number) {
    int open_count = 0;
    for (int i = 0; i < NUM_TUNNELS; i++) {
        if (GetTunnel(i)->tunnel_open) open_count++;
    }
    if (open_count <= MIN_OPEN_TUNNELS) {
        return false;
    }

    // numer 0: pierwszy otwarty
    for (int i = 0; i < NUM_TUNNELS; i++) {
        if (GetTunnel(i)->tunnel_open && (number == 0 || number == i + 1)) {
            GetTunnel(i)->tunnel_open = false;
            return true;
        }
    }
    return false;
}

// gdy wszystkie wejscia zawalone, po czasie ginie krolowa
void check_all_tunnels_closed() {
    static time_t closed_since = 0;

    for (int i = 0; i < NUM_TUNNELS; i++) {
        if (GetTunnel(i)->tunnel_open) return;
    }
    if (closed_since == 0) {
        closed_since = time(NULL);
    }
    if (time(NULL) - closed_since >= COLLAPSE_END_SEC) {
        *is_queen_alive = 0;
    }
}

// Zwraca katalog, w ktorym lezy uruchomiony program
std::string ExeDir() {
    char path[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", path, sizeof(path) - 1);

    //obsluga bledu
    if (len == -1) {
        Error(ErrorType::ERROR_READ, ErrorSource::SOURCE_MAIN_ANTHILL, 
        "Blad odczytu sciezki programu",errno);
        return ".";
    }
    path[len] = '\0';

    std::string s(path);
    return s.substr(0, s.find_last_of('/'));
}





//funkcje zapisu do pliku logow
//lista inicjalizujaca pozwala zapisac dowolna ilosc ciagow znakow
void saveLogs(FILE* fileLog, const std::string& text) {
    time_t t = time(NULL);
    struct tm* time = localtime(&t);

    if (fileLog != NULL && time != NULL) {
        fprintf(fileLog, "[%02d:%02d:%02d] : [%s] \n",
            time->tm_hour,
            time->tm_min,
            time->tm_sec,
            text.c_str() //funkcja c++ do zapisu ciagu znakow
        );
        fflush(fileLog);
    }
}
//zapis stopki do logu
void saveFooter(FILE* fileLog){
    if (fileLog != NULL) {
        fprintf(fileLog,
            "=============================NEW SIMULATION===============================\n"
        );
        fflush(fileLog);
    }
}






//-----------------------( Tworzenie potoku )-------------------------//
int CreatePipe(int (&pipeFd)[2]) {
    //obsluga bledu
    if (pipe(pipeFd) == -1) {
        Error(ErrorType::ERROR_PIPE, ErrorSource::SOURCE_MAIN_ANTHILL,
        "blad utworzenia pipe",errno);
        return -1;
    }
    return 0;
}



// Gniazdo powstaje przed mrowkami, zeby mialy sie z czym polaczyc
int CreateTunnelSocket() {
    int fd = socket(AF_UNIX, SOCK_SEQPACKET, 0);
    if (unlink(socket_path().c_str()) == -1 && errno != ENOENT) {   // po awarii
        perror("unlink");
    }
    sockaddr_un address;
    socklen_t length = tunnel_address(address);

    if (fd == -1 ||
        fcntl(fd, F_SETFD, FD_CLOEXEC) == -1 ||   // mrowki go nie dziedzicza
        bind(fd, reinterpret_cast<sockaddr*>(&address), length) == -1 ||
        chmod(socket_path().c_str(), 0600) == -1 ||
        listen(fd, SOMAXCONN) == -1) {
        Error(ErrorType::ERROR_SOCKET, ErrorSource::SOURCE_MAIN_ANTHILL,
              "blad gniazda tunnel", errno);
        return -1;
    }
    return fd;
}

pid_t StartTunnel(int listenFd, int antPipe[2]) {

    pid_t pid = fork();

    if (pid == -1) {
        Error(ErrorType::ERROR_FORK, ErrorSource::SOURCE_MAIN_ANTHILL,
              "Blad tworzenia procesu tunnel", errno);
        return -1;
    }

    if (pid == 0) {
        check(prctl(PR_SET_PDEATHSIG, SIGUSR2), ErrorSource::SOURCE_MAIN_ANTHILL, "prctl");
        check(fcntl(listenFd, F_SETFD, 0), ErrorSource::SOURCE_MAIN_ANTHILL, "fcntl");       // tunnel dziedziczy gniazdo
        check(close(antPipe[0]), ErrorSource::SOURCE_MAIN_ANTHILL, "close");
        check(dup2(antPipe[1], STDOUT_FILENO), ErrorSource::SOURCE_MAIN_ANTHILL, "dup2");   // zdarzenia ida do main jak od mrowek
        check(close(antPipe[1]), ErrorSource::SOURCE_MAIN_ANTHILL, "close");

        std::string path = ExeDir() + "/tunnel";
        std::string fd = std::to_string(listenFd);

        execl(path.c_str(), "tunnel", fd.c_str(), static_cast<char*>(nullptr));

        Error(ErrorType::ERROR_EXEC, ErrorSource::SOURCE_MAIN_ANTHILL,
              "Blad uruchomienia procesu tunnel", errno);
        _exit(1);
    }

    return pid;
}



//----------------------(tworzenie procesu krolowej)-------------------//
pid_t Queen_born(int antWriteFd, int antPipeReadFd,pid_t pgid) {
    pid_t pid = fork();

    //obsluga bledu
    if (pid == -1) { 
        Error(ErrorType::ERROR_FORK, ErrorSource::SOURCE_MAIN_ANTHILL, 
        "Blad uruchomienia procesu Queen",errno); 
        return -1;
    }

    if (pid == 0) {
        check(prctl(PR_SET_PDEATHSIG, SIGUSR2), ErrorSource::SOURCE_MAIN_ANTHILL, "prctl");
        check(close(antPipeReadFd), ErrorSource::SOURCE_MAIN_ANTHILL, "close");

        std::string antFd = std::to_string(antWriteFd);
        std::string pgidStr = std::to_string(pgid);
        std::string path = ExeDir() + "/ant_queen";

        execl(path.c_str(), "ant_queen", antFd.c_str(), pgidStr.c_str(), static_cast<char*>(nullptr));
        Error(ErrorType::ERROR_EXEC, ErrorSource::SOURCE_MAIN_ANTHILL,
        "Blad uruchomienia ant_queen",errno);
        _exit(1);
    }
    return pid;
}


//--------------------( Tworzenie procesu mrowki )--------------------//
pid_t Ant_born(int i, int antPipe[2], pid_t pgid) {
    pid_t pid = fork();

    // Obsługa błędu fork()
    if (pid == -1) {
        Error(
            ErrorType::ERROR_FORK,
            ErrorSource::SOURCE_MAIN_ANTHILL,
            "Blad tworzenia procesu Ant",
            errno
        );
        return -1;
    }

    // Proces potomny: mrowka
    if (pid == 0) {
        // Dolaczenie do grupy mrowek po stronie dziecka (pgid == 0 => nowa grupa).
        // setpgid z rodzica zawodzi z EACCES, jesli dziecko zdazylo zrobic exec,
        // a wtedy kill(-pgid, SIGUSR2) nie dochodzilo do mrowek.
        setpgid(0, pgid);

        // Mrówka nie czyta z antPipe.
        check(close(antPipe[0]), ErrorSource::SOURCE_MAIN_ANTHILL, "close");

        // Przekierowanie stdout do antPipe.
        if (dup2(antPipe[1], STDOUT_FILENO) == -1) {
            Error(
                ErrorType::ERROR_DUP2,
                ErrorSource::SOURCE_MAIN_ANTHILL,
                "Blad przekierowania STDOUT procesu Ant",
                errno
            );
            _exit(static_cast<int>(ErrorType::ERROR_DUP2));
        }

        check(close(antPipe[1]), ErrorSource::SOURCE_MAIN_ANTHILL, "close");

        // Przygotowanie argumentów dla programu ant.
        std::string antId = std::to_string(i);
        std::string antPath = ExeDir() + "/ant";

        execl(
            antPath.c_str(),
            "ant",
            antId.c_str(),
            static_cast<char*>(nullptr)
        );

        // Wykonuje się tylko wtedy, gdy execl() zawiedzie.
        Error(
            ErrorType::ERROR_EXEC,
            ErrorSource::SOURCE_MAIN_ANTHILL,
            "Blad uruchomienia pliku wykonywalnego ant",
            errno
        );

        _exit(static_cast<int>(ErrorType::ERROR_EXEC));
    }
    // Proces rodzica: main.
    return pid;
}

//---------------------------( Tworzenie procesu TUI )----------------//
pid_t StartTui(int readFd, int writeFd, int commandReadFd, int commandWriteFd) {
    pid_t pid = fork();

    if (pid == -1) {
        Error(ErrorType::ERROR_FORK,
              ErrorSource::SOURCE_MAIN_ANTHILL,
              "Blad uruchomienia procesu TUI",errno);
        return -1;
    }

    if (pid == 0) {
        check(prctl(PR_SET_PDEATHSIG, SIGUSR2), ErrorSource::SOURCE_MAIN_ANTHILL, "prctl");
        check(close(writeFd), ErrorSource::SOURCE_MAIN_ANTHILL, "close");
        check(close(commandReadFd), ErrorSource::SOURCE_MAIN_ANTHILL, "close");

        std::string fdRead = std::to_string(readFd);
        std::string fdWrite = std::to_string(commandWriteFd);
        std::string path = ExeDir() + "/tui";

        execl(path.c_str(),
              "tui",
              fdRead.c_str(),
              fdWrite.c_str(),
              static_cast<char*>(nullptr));

        Error(ErrorType::ERROR_EXEC,ErrorSource::SOURCE_MAIN_ANTHILL,
              "Blad uruchamiania TUI",errno);

        _exit(1);
    }

    return pid;
}

std::string messageFromAnt(char buffer[256], std::string& pending, ssize_t bytesRead, int& population, int& food) {
    std::string events;

    pending.append(buffer, bytesRead);
    std::size_t pos;

    while ((pos = pending.find('\n')) != std::string::npos) {
        std::string event = pending.substr(0, pos);
        pending.erase(0, pos + 1);

        std::string type = event.substr(0, event.find(' '));

        // --- od mrowek ---
        // pid mrowki jest na koncu linii: (pid N)
        int ant_pid = 0;
        std::size_t pid_pos = event.find("(pid ");
        if (pid_pos != std::string::npos) {
            sscanf(event.c_str() + pid_pos, "(pid %d)", &ant_pid);
        }

        if (type == "ANT_BORN") {
            ant_pids.push_back(ant_pid);
            P(sem_population);
            population++;
            V(sem_population);
        }
        else if (type == "ANT_DEAD") {
            ant_pids.erase(std::remove(ant_pids.begin(), ant_pids.end(), ant_pid), ant_pids.end());
            P(sem_population);
            population--;
            V(sem_population);
        }
        // --- od krolowej ---
        else if (type == "ANTS_ALIVE") {
            continue;   // tylko budzi main - nie idzie do TUI ani do logu
        }
        events += event + "\n";
    }

    return events;
}






std::string messageFromTui(char buffer[256],std::string& pending, ssize_t bytesRead, pid_t queenPid, pid_t pgid){
    std::string events;
    
    pending.append(buffer, bytesRead);
    std::size_t pos;

    while ((pos = pending.find('\n')) != std::string::npos) {
        std::string event = pending.substr(0, pos);
        pending.erase(0, pos + 1);

        // type = pierwsze slowo z TEJ linii
        std::string typeTui = event.substr(0, event.find(' '));

        
        if (typeTui == "QUIT") {

            // Zatrzymaj grupę mrówek, ale tylko jeśli PGID jest poprawny.
            if (pgid > 0 && pgid != getpgrp()) {
                if (kill(-pgid, SIGUSR2) == -1 && errno != ESRCH) {
                    perror("kill ant group");
                }
            }

            // Królowa może już nie istnieć.
            if (queenPid > 0) {
                if (kill(queenPid, SIGUSR2) == -1 && errno != ESRCH) {
                    perror("kill queen");
                }
            }

            // mrowki od krolowej, ktore nie trafily do grupy
            for (pid_t ant : ant_pids) {
                if (ant > 0) kill(ant, SIGUSR2);
            }

            shutdown_started = true;
        }
        else if (typeTui == "QUEEN_KILL") {

            if (queenPid > 0) {
                if (kill(queenPid, SIGUSR1) == -1 && errno != ESRCH) {
                    perror("kill SIGUSR1");
                }
            }
        }
        else if (typeTui == "ANT_KILL") {
            int number;

            if (sscanf(event.c_str(), "ANT_KILL %d", &number) == 1) {

                for (std::size_t i = 0; i < ant_pids.size() && static_cast<int>(i) < number; i++) {
                    if (ant_pids[i] > 0) kill(ant_pids[i], SIGUSR2);
                }
            }
        }

        else if (typeTui == "ANTHILL_EXPANSION") {
            //
        }
        else if (typeTui == "TUNNEL_COLLAPSE") {
            //
        }
    }
    return events;
}




//---------------(funkcja przekazujaca wartosci event do tui)------------------//
void event_to_tui(int tuiWriteFd, const std::string& event) {
    std::string message = "EVENT " + event + "\n";

    std::size_t sent = 0;
    while (sent < message.size()) {
        ssize_t bytesWritten = write(
            tuiWriteFd,
            message.data() + sent,
            message.size() - sent
        );

        if (bytesWritten > 0) {
            sent += static_cast<std::size_t>(bytesWritten);
        }
        else if (bytesWritten == -1 && errno == EINTR) {
            continue;
        }
        else {
            Error(ErrorType::ERROR_WRITE, ErrorSource::SOURCE_MAIN_ANTHILL,
            "Blad wysylania danych event do TUI",errno);
            break;
        }
    }
}

void close_simulation(pid_t queenPid, pid_t tuiPid, std::vector<pid_t> processes, bool data_read){
    // czy wszystko skonczylo sie juz w poprzedniej iteracji
    bool was_done = ants_finished && queen_finished;

    // Sprawdzanie mrówek
    if (!ants_finished) {
        bool all_finished = true;

        for (size_t i = 0; i < processes.size(); i++) {
            pid_t pid = processes[i];

            pid_t result = waitpid(pid, nullptr, WNOHANG);

            if (result == 0) {
                all_finished = false;
            }
        }
        ants_finished = all_finished;
    }

    // Sprawdzanie królowej
    if (!queen_finished) {
        pid_t result = waitpid(queenPid, nullptr, WNOHANG);

        if (result == queenPid || (result == -1 && errno == ECHILD)) {
            queen_finished = true;
        }
    }

    // TUI dostaje sygnal dopiero, gdy potoki zostaly oproznione
    if (ants_finished && queen_finished && !tui_finished && was_done && !data_read) {
        check(kill(tuiPid, SIGUSR2), ErrorSource::SOURCE_MAIN_ANTHILL, "kill");
        tui_finished = true;
    }
}
