#include <iostream>
#include <string>
#include <vector>

#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <cstdio>
#include <initializer_list>
#include <poll.h>
#include <signal.h> //sigusr
#include <sys/socket.h>
#include <cerrno>
#include <sys/ipc.h> //usuniecie pamieci wspoldzielonej na koncu
#include <sys/shm.h>
#include <sys/sem.h> // semafory

#include "../common/error_handler/error_handler.hpp"
#include "../common/shared_memory/shared_memory.hpp" // klucze do pamieci wspoldzielonej

#include "main_anthill.hpp"

bool shutdown_started = false;
bool ants_finished = false;
bool queen_finished = false;
bool tui_finished = false;

std::chrono::steady_clock::time_point shutdown_timer_start;
bool shutdown_timer_started = false;

//--------------------------( MAIN )------------------------------------//
int main() {
    init_share_mem(&food, 1,SHM_FOOD);
    init_share_mem(&population, 1,SHM_POP);
    init_share_mem(&eggs, 1, SHM_EGGS);
    init_share_mem(&granary_volume, 1, SHM_GRANARY);
    init_share_mem(&is_queen_alive, 1, SHM_QUEEN_ALIVE);

    init_share_mem(&granary_ants, 1, SHM_GRANARY_ANTS);
    init_share_mem(&tunnel1, 1, SHM_TUN1);
    init_share_mem(&tunnel2, 1, SHM_TUN2);
    init_share_mem(&tunnel3, 1, SHM_TUN3);
    for (int i = 0; i < NUM_TUNNELS; i++) {
        GetTunnel(i)->open_in = 1;
    }

    init_semaphores();

    *food = 0;
    *population = 0;
    *eggs = 0;
    *granary_volume = STARTING_VOLUME;
    *is_queen_alive = 0;

    //potoki
    int antPipe[2];
    int tuiPipe[2];
    int tuiToMain[2];

    bool running = true;
    int pollResult;
    pid_t pgid = 0; // grupa pgid (mrowki)

    //SIGUSR1 i SIGUSR2
    struct sigaction sig1 = {};
    struct sigaction sig2 = {};
    sig1.sa_handler = sig_handler1;
    sig2.sa_handler = sig_handler2;
    sigemptyset(&sig1.sa_mask);
    sigemptyset(&sig2.sa_mask);
    sigaction(SIGUSR1, &sig1, NULL);
    sigaction(SIGUSR2, &sig2, NULL);

    //trzeci sygnal: zawalenie tunelu
    struct sigaction sig3 = {};
    sig3.sa_sigaction = sig_handler_tunnel;
    sig3.sa_flags = SA_SIGINFO;
    sigemptyset(&sig3.sa_mask);
    sigaction(SIGRTMIN, &sig3, NULL);

    signal(SIGPIPE, SIG_IGN);   // zamkniete TUI nie zabija main


    //------------otwarcie pliku do zapisu logow----------------//
    FILE* fileLog = fopen("../logs/logs.log", "a");
    //obsluga bledu
    if (fileLog == NULL){
        Error(ErrorType::ERROR_FILE_NOT_FOUND, ErrorSource::SOURCE_MAIN_ANTHILL, 
        "blad otwarcia pliku logs.log", errno);
    }
    saveFooter(fileLog); //zapis stopki



    //------------Tworzenie potokow komunikacji-----------------//
    // Utworzenie potoku Ant
    //obsluga bledu
    if (CreatePipe(antPipe) != 0) {
        return -1;
    }
    // Utworzenie potoku do TUI
    //obsluga bledu
    if (CreatePipe(tuiPipe) != 0) {
        close(antPipe[0]);
        close(antPipe[1]);
        return -1;
    }
    // Utworzenie potoku z TUI
    //obsluga bledu
    if (CreatePipe(tuiToMain) != 0) {
        close(antPipe[0]);
        close(antPipe[1]);
        close(tuiPipe[0]);
        close(tuiPipe[1]);
        return -1;
    }
    // Uruchomienie TUI z koncem odczytujacym tuiPipe
    pid_t tuiPid = StartTui(tuiPipe[0],tuiPipe[1],tuiToMain[0],tuiToMain[1]);
    //obsluga bledu
    if (tuiPid == -1) {
        close(antPipe[0]);
        close(antPipe[1]);
        close(tuiPipe[0]);
        close(tuiPipe[1]);
        // bez return program szedl dalej z tuiPid == -1, a potem kill(-1, SIGUSR2)
        // i waitpid(-1, ...) dzialaly na WSZYSTKIE procesy uzytkownika
        remove_share_mem(SHM_FOOD);
        remove_share_mem(SHM_POP);
        remove_share_mem(SHM_EGGS);
        return -1;
    }

    // main nie potrzebuje wlasnej kopii konca odczytujacego TUI
    close(tuiPipe[0]);
    close(tuiToMain[1]);




    std::vector<pid_t> processes;

    // Uruchomienie tunnel
    int tunnelSocket = CreateTunnelSocket();
    pid_t TunnelPid = -1;
    if (tunnelSocket != -1) {
        TunnelPid = StartTunnel(tunnelSocket, antPipe);
        close(tunnelSocket);
    }

    // Utworzenie poczatkowych procesow mrowek
    for (int i = 1; i <= STARTING_ANTS; ++i) {
        pid_t pid = Ant_born(i, antPipe, pgid);

        if (pid == -1) {
            continue;
        }

        if (pgid == 0) {
            pgid = pid; //pierwsza mrowka zostaje liderem i kazda kolejna nalezy do grupy pgid
        }

        // EACCES = dziecko zdazylo zrobic exec (a samo wykonalo setpgid po swojej stronie)
        if (setpgid(pid, pgid) == -1 && errno != EACCES) {
            Error(ErrorType::ERROR_PGID, ErrorSource::SOURCE_MAIN_ANTHILL, 
            "blad utworzenia grupy mrowek", errno);
        }

        processes.push_back(pid);
    }

    // Utworzenie procesu krolowej
    *is_queen_alive = 1;   // przed fork, inaczej krolowa moze zobaczyc 0
    pid_t queenPid = Queen_born(antPipe[1], antPipe[0], pgid);
    if (queenPid == -1) {
        *is_queen_alive = 0;
    }

    // main nie zapisuje bezposrednio do antPipe
    close(antPipe[1]);

    //bufory
    char bufferAnt[256];
    char bufferTui[256];
    
    std::string pendingAnt;
    std::string pendingTui;
    std::string pendingEnvironment;

    int last_volume = *granary_volume;
    bool tui_closed = false;

    //glowna petla programu
    while (running) {

        std::string messageAnt;

        struct pollfd potoki[2];

        potoki[0].fd = antPipe[0];
        potoki[0].events = POLLIN;

        potoki[1].fd = tuiToMain[0];
        potoki[1].events = POLLIN;

        do {
            pollResult = poll(potoki, 2, 100);
        } while (pollResult == -1 && errno == EINTR);

        if (pollResult == -1) {
            Error(ErrorType::ERROR_POLL, ErrorSource::SOURCE_MAIN_ANTHILL,
                "Blad funkcji poll",errno);
        }

        // sprzatanie zakonczonych mrowek startowych (dzieci maina)
        for (auto it = processes.begin(); it != processes.end(); ) {
            pid_t r = waitpid(*it, NULL, WNOHANG);
            if (r == *it || (r == -1 && errno == ECHILD)) {
                it = processes.erase(it);   // zebrana, juz jej nie potrzebujemy
            }
            else {
                ++it;
            }
        }
        //sprawdzenie, czy krolowa zakonczyla proces
        if (queenPid > 0) {
            int status;
            pid_t result = waitpid(queenPid, &status, WNOHANG);

            if (result == queenPid) {
                *is_queen_alive = 0;
                queen_finished = true;
                queenPid = -1;
            }
        }

        if (tunnel_to_close != -1) {
            close_tunnel(tunnel_to_close);
            tunnel_to_close = -1;
        }
        check_all_tunnels_closed();

        bool data_read = false;

        for (int i = 0; i < 2; i++) {
            if (potoki[i].revents & (POLLIN | (i == 1 ? POLLHUP : 0))) {
                switch (i) {
                    //wiadomosc od mrowek
                    case 0: {
                        ssize_t bytesReadAnt = read(antPipe[0], bufferAnt, sizeof(bufferAnt) - 1);
                        if (bytesReadAnt > 0) {
                            data_read = true;
                            messageAnt = messageFromAnt(bufferAnt, pendingAnt, bytesReadAnt, *population, *food);
                        }
                        break;
                    }
                    // wiadomosc od TUI
                    case 1: {
                        ssize_t bytesReadTui = read(tuiToMain[0], bufferTui, sizeof(bufferTui) - 1);
                        if (bytesReadTui > 0) {
                            messageFromTui(bufferTui, pendingTui, bytesReadTui, queenPid, pgid) ;
                        }
                        else if (bytesReadTui == 0 && !tui_closed) {
                            // TUI zamkniete (np. Ctrl+Q): konczymy jak po quit
                            tui_closed = true;
                            char quit[256] = "QUIT\n";
                            messageFromTui(quit, pendingTui, 5, queenPid, pgid);
                            close(tuiToMain[0]);
                            tuiToMain[0] = -1;
                        }
                        break;
                    }   
                }
            }
        }
        if (*granary_volume != last_volume) {
            last_volume = *granary_volume;
            messageAnt += "GRANARY_VOLUME " + std::to_string(last_volume) + "\n";
        }
        // Przekazanie zdarzen do TUI
        std::size_t start = 0;
        std::size_t end;
        while ((end = messageAnt.find('\n', start)) != std::string::npos) {
            std::string event = messageAnt.substr(start, end - start);
            start = end + 1;

            if (event.empty()) {
                continue;
            }
            if (!tui_closed) {
                event_to_tui(tuiPipe[1], event);
            }
            saveLogs(fileLog, event);
        }
        if (shutdown_started){
            
            if (TunnelPid > 0) {
                kill(TunnelPid, SIGUSR2);   // tunnel konczy petle (running = false)
            }
            close_simulation(queenPid, tuiPid, processes, data_read);
            if (ants_finished == true){
                if(queen_finished == true){
                    if (tui_finished == true){
                        running = false;
                        break;
                    }
                }
            }
        }
    }

    



    // Przekazanie ostatniego komunikatu bez znaku nowej linii
    if (!pendingAnt.empty()) {
        std::size_t sent = 0;

        while (sent < pendingAnt.size()) {
            ssize_t bytesWritten = write(
                tuiPipe[1],
                pendingAnt.data() + sent,
                pendingAnt.size() - sent
            );

            if (bytesWritten > 0) {
                sent += static_cast<std::size_t>(bytesWritten);
            }
            else if (bytesWritten == -1 && errno == EINTR) {
                continue;
            }
            else {
                //obsluga bledu
                Error(ErrorType::ERROR_WRITE, ErrorSource::SOURCE_MAIN_ANTHILL,
                "Blad przekazywania ostatniego komunikatu do TUI",errno);
                break;   // bez break przy bledzie petla kręcila sie w nieskonczonosc
            }
        }
    }
    close(tuiToMain[0]);
    close(antPipe[0]);
    close(tuiPipe[1]);


    // Oczekiwanie na zakonczenie mrowek
    for (pid_t pid : processes) {
        int childStatus;

        while (waitpid(pid, &childStatus, 0) == -1) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == ECHILD) {
                break;   // mrowka juz zebrana przez close_simulation() - to nie blad
            }
            //obsluga bledu
            Error(ErrorType::ERROR_WAITPID, ErrorSource::SOURCE_MAIN_ANTHILL,
            "Blad waitpid dla Ant",errno);
            break;
        }
    }
    // Oczekiwanie na zakonczenie TUI
    int tuiStatus;

    while (waitpid(tuiPid, &tuiStatus, 0) == -1) {
        if (errno == EINTR) {
            continue;
        }
        //obsluga bledu
        Error(ErrorType::ERROR_WAITPID, ErrorSource::SOURCE_MAIN_ANTHILL,
        "Blad waitpid dla TUI",errno);
        break;
    }



    // Oczekiwanie na zakonczenie tunnel (wczesniej zostawal jako zombie/sierota)
    if (TunnelPid > 0) {
        kill(TunnelPid, SIGUSR2);
        int tunnelStatus;
        while (waitpid(TunnelPid, &tunnelStatus, 0) == -1) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
    }

    // sprzatanie pamieci wspoldzielonej (inaczej kolejne uruchomienie dziedziczy stare wartosci)
    remove_share_mem(SHM_FOOD);
    remove_share_mem(SHM_POP);
    remove_share_mem(SHM_EGGS);
    remove_share_mem(SHM_GRANARY);
    remove_share_mem(SHM_QUEEN_ALIVE);
    remove_share_mem(SHM_GRANARY_ANTS);
    remove_share_mem(SHM_TUN1);
    remove_share_mem(SHM_TUN2);
    remove_share_mem(SHM_TUN3);
    
    //usuwanie semaforow
    semctl(sem_food, 0, IPC_RMID);
    semctl(sem_eggs, 0, IPC_RMID);
    semctl(sem_population, 0, IPC_RMID);
    semctl(sem_gran_vol, 0, IPC_RMID);

    std::cout << "Wszystkie procesy zakonczone.\n";
    if (fileLog != NULL) {   // fclose(NULL) to crash, gdy nie udalo sie otworzyc logs.log
        fclose(fileLog);
    }
    return 0;
}









