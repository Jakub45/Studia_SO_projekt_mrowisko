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

#include "../common/error_handler/error_handler.hpp"
#include "../common/shared_memory/shared_memory.hpp" // klucze do pamieci wspoldzielonej

#include "main_anthill.hpp"

bool shutdown_started = false;
bool ants_finished = false;
bool queen_finished = false;
bool tui_finished = false;

int *food = nullptr;
int *eggs = nullptr;
int *population = nullptr;

const int K = 3000; //zmienione dla testow
int granary_volume = 10000; //zmienone dla testow

// Usuwa segment pamieci wspoldzielonej o podanym kluczu (po zakonczeniu symulacji).
static void remove_share_mem(int key) {
    int shm_id = shmget(key, sizeof(int), 0666);
    if (shm_id != -1) {
        shmctl(shm_id, IPC_RMID, NULL);
    }
}

//--------------------------( MAIN )------------------------------------//
int main() {
    // zmienne
    int max_population = 1000;
    int starting_ants = 1000;
    bool is_queen_alive = 0;
    int num_of_tun = 3;


    init_share_mem(&food, 1,SHM_FOOD);
    init_share_mem(&population, 1,SHM_POP);
    init_share_mem(&eggs, 1, SHM_EGGS);
    // segment z poprzedniego uruchomienia mogl zachowac stare wartosci
    *food = 0;
    *population = 0;
    *eggs = 0;


    //potoki
    int antPipe[2];
    int tuiPipe[2];
    int tuiToMain[2];
    int tunnelPipeIn[2];
    int tunnelPipeOut[2];
    int queenPipe[2];
    int queenOutPipe[2];

    bool running = true;
    bool tunnel_stopped = false;   // czy tunnel dostal juz SIGUSR2
    int pollResult;
    int laid_seen = 0;   // ile EGG_LAID main juz przetworzyl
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
    // Utworzenie potoku do Queen
    //obsluga bledu
    if (CreatePipe(queenPipe) != 0) {
        close(tuiToMain[0]);
        close(tuiToMain[1]);
        close(antPipe[0]);
        close(antPipe[1]);
        close(tuiPipe[0]);
        close(tuiPipe[1]);
        return -1;
    }
    if (CreatePipe(queenOutPipe) != 0) {
        close(queenPipe[0]);
        close(queenPipe[1]);
        close(tuiToMain[0]);
        close(tuiToMain[1]);
        close(antPipe[0]);
        close(antPipe[1]);
        close(tuiPipe[0]);
        close(tuiPipe[1]);
        return -1;
    }
    if (CreatePipe(tunnelPipeIn) != 0){
        close(queenPipe[0]);
        close(queenPipe[1]);
        close(queenOutPipe[0]);
        close(queenOutPipe[1]);
        close(tuiToMain[0]);
        close(tuiToMain[1]);
        close(antPipe[0]);
        close(antPipe[1]);
        close(tuiPipe[0]);
        close(tuiPipe[1]);
        return -1;
    }
    if (CreatePipe(tunnelPipeOut) != 0){
        close(tunnelPipeIn[0]);
        close(tunnelPipeIn[1]);
        close(queenPipe[0]);
        close(queenPipe[1]);
        close(queenOutPipe[0]);
        close(queenOutPipe[1]);
        close(tuiToMain[0]);
        close(tuiToMain[1]);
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
    std::vector<AntChannel> antChannels;

    // Utworzenie poczatkowych procesow mrowek
    for (int i = 1; i <= starting_ants; ++i) {
        int antSocket[2];

        if (socketpair(AF_UNIX, SOCK_SEQPACKET, 0, antSocket) == -1) {
            Error(ErrorType::ERROR_SOCKET, ErrorSource::SOURCE_MAIN_ANTHILL, 
            "blad socket dla mrowek", errno);
        }

        pid_t pid = Ant_born(i, antPipe, antSocket, pgid);

        if (pid == -1) {
            close(antSocket[0]);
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

        antChannels.push_back({i,pid,antSocket[0]});
    }

    /*
    // Uruchemienie tunnel
    pid_t TunnelPid = StartTunnel(tunnelPipeOut, tunnelPipeIn, antChannels);
    close(tunnelPipeOut[1]);
    close(tunnelPipeIn[0]);   // main tylko pisze do tunnel
    for (const auto& ant : antChannels) {
        close(ant.fd);
    }
    */

    // Utworzenie procesu krolowej
    pid_t queenPid = Queen_born(queenPipe[0], queenPipe[1], antPipe[1], antPipe[0], queenOutPipe[0], queenOutPipe[1], pgid);
    close(queenPipe[0]);
    close(queenOutPipe[1]);   // main tylko czyta od krolowej
        if (queenPid == -1) {
        // Blad juz zalogowany w Queen_born. Dawniej tu zamykano antPipe i tuiPipe
        // (oraz po raz drugi queenPipe[0] i tuiPipe[0]), a petla glowna dalej z nich
        // korzystala - symulacja zostaje, tylko bez krolowej.
        is_queen_alive = false;
    }
    else{
        is_queen_alive = true;
    }

    // main nie zapisuje bezposrednio do antPipe
    close(antPipe[1]);

    //bufory
    char bufferAnt[256];
    char bufferQueen[256];
    char bufferTui[256];
    
    std::string pendingAnt;
    std::string pendingQueen;
    std::string pendingTui;
    std::string pendingEnvironment;

    //glowna petla programu
    while (running) {

        std::string messageAnt;
        std::string messageQueen;

        struct pollfd potoki[3];

        potoki[0].fd = antPipe[0];
        potoki[0].events = POLLIN;

        potoki[1].fd = queenOutPipe[0];
        potoki[1].events = POLLIN;

        potoki[2].fd = tuiToMain[0];
        potoki[2].events = POLLIN;

        // Wiadomosc do krolowej
        if (is_queen_alive) {
            message_to_queen(*population, granary_volume, *food, max_population, queenPipe[1], laid_seen);
        }



        do {
            pollResult = poll(potoki, 3, 100);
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
        
        for (int i = 0; i < 3; i++) {
            if (potoki[i].revents & POLLIN) {
                switch (i) {
                    //wiadomosc od Ant
                    case 0: {
                        ssize_t bytesReadAnt = read(antPipe[0], bufferAnt, sizeof(bufferAnt) - 1);
                        if (bytesReadAnt > 0) {
                            messageAnt = messageFromAnt(bufferAnt, pendingAnt, bytesReadAnt, *population, *food);
                        }
                        break;
                    }


                    // Wiadomosc od krolowej
                    case 1: {
                        ssize_t bytesReadQueen = read(queenOutPipe[0], bufferQueen, sizeof(bufferQueen) - 1 );
                        if (bytesReadQueen > 0) {
                            messageQueen = messageFromQueen(bufferQueen,pendingQueen,bytesReadQueen,*food,*eggs,laid_seen, is_queen_alive);
                        }
                        break;
                    }

                    // wiadomosc od TUI
                    case 2: {
                        ssize_t bytesReadTui = read(tuiToMain[0], bufferTui, sizeof(bufferTui) - 1);
                        if (bytesReadTui > 0) {
                            messageFromTui(bufferTui, pendingTui, bytesReadTui, queenPid,tuiPid, pgid) ;
                        }
                        break;
                    }   
                }
            }
        }
        // Polaczenie komunikatow
        std::string message = messageQueen + messageAnt;

        // Przekazanie zdarzen do TUI
        std::size_t start = 0;
        std::size_t end;
        while ((end = message.find('\n', start)) != std::string::npos) {
            std::string event = message.substr(start, end - start);
            start = end + 1;

            if (event.empty()) {
                continue;
            }

            event_to_tui(tuiPipe[1], event);
            saveLogs(fileLog, event);
        }

        // Aktualizacja stanu do TUI
        condition_to_tui(tuiPipe[1], is_queen_alive, *population, granary_volume, *food, *eggs, num_of_tun);

        message_to_tunnel(tunnelPipeIn[1], granary_volume);

        if (shutdown_started){
            /*
            if (!tunnel_stopped && TunnelPid > 0) {
                kill(TunnelPid, SIGUSR2);   // tunnel konczy petle (running = false)
                tunnel_stopped = true;
            }
            */
            close_simulation(pgid, queenPid, tuiPid, processes);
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
    close(queenPipe[1]);
    close(queenOutPipe[0]);
    close(antPipe[0]);
    close(tuiPipe[1]);
    close(tunnelPipeIn[1]);   // tunnel dostaje EOF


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
    /*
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
    */

    // sprzatanie pamieci wspoldzielonej (inaczej kolejne uruchomienie dziedziczy stare wartosci)
    remove_share_mem(SHM_FOOD);
    remove_share_mem(SHM_POP);
    remove_share_mem(SHM_EGGS);

    std::cout << "Wszystkie procesy zakonczone.\n";
    if (fileLog != NULL) {   // fclose(NULL) to crash, gdy nie udalo sie otworzyc logs.log
        fclose(fileLog);
    }
    return 0;
}









