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

#include "../common/error_handler/error_handler.hpp"

bool shutdown_started = false;
bool ants_finished = false;
bool queen_finished = false;
bool tui_finished = false;

const int K = 300;//stala globalna K (maksymalna pojemnosc gniazda)
int granary_volume = 2; //zmienna globalna granary_volume (aktualna pojemnosc spichlerza)


struct AntChannel {
    int id;
    pid_t pid;
    int fd;
};


std::string ExeDir();

int CreatePipe(int (&pipeFd)[2]);

pid_t StartTunnel(int tunnelPipeOut[2], const std::vector<AntChannel>& ants);
pid_t Queen_born(int readFd, int writeFd, int antWriteFd, int antPipeReadFd, int outReadFd, int outWriteFd, pid_t pgid);
pid_t Ant_born(int i, int antPipe[2],int antSocket[2]);
pid_t StartTui(int readFd, int writeFd, int commandReadFd, int commandWriteFd);

void saveLogs(FILE* fileLog, const std::string& text);
void saveFooter(FILE* fileLog);

void event_to_tui(int tuiWriteFd, const std::string& event);

void condition_to_tui(int tuiWriteFd, int queen, int pop, int gran, int food, int eggs, int tun);
void message_to_queen(int population, int granary_volume, int food, int max_population, int queenWriteFd, int laid_seen);
void message_to_tunnel(int tunWriteFd, int granary_volume);


void close_simulation(pid_t pgid, pid_t queenPid, pid_t tuiPid,std::vector<pid_t> processes);

std::string messageFromQueen(char buffer[256], std::string& pending, ssize_t bytesRead, int& food, int& eggs,int& laid_seen, bool& is_queen_alive);
std::string messageFromAnt(char buffer[256], std::string& pending, ssize_t bytesRead, int& population, int& food);
std::string messageFromTui(char buffer[256],std::string& pending, ssize_t bytesRead, pid_t queenPid, pid_t tuiPid, pid_t pgid);

void sig_handler1(int sig){
    if (granary_volume == (K * 2)){
        return;
    }
    else if (granary_volume <= K ){
        granary_volume = granary_volume * 2;
    }
    else
        granary_volume = (K * 2);
    return;
}
void sig_handler2(int sig){
    (void)sig; //zeby uciszyc kompilator
    //dorobic obsluge zmniejszenia mrowiska o polowe
    return;
}





















//--------------------------( MAIN )------------------------------------//
int main() {
    // zmiennep
    int max_population = 300;
    int start = 10;

    bool is_queen_alive = 0;
    int population = 0;
    int food = 0;
    int eggs = 0;
    int num_of_tun = 3;

    int antPipe[2];

    int tuiPipe[2];
    int tuiToMain[2];

    int tunnelPipeIn[2];
    int tunnelPipeOut[2];

    int queenPipe[2];
    int queenOutPipe[2];

    bool running = true;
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
    }

    // main nie potrzebuje wlasnej kopii konca odczytujacego TUI
    close(tuiPipe[0]);
    close(tuiToMain[1]);




    std::vector<pid_t> processes;
    std::vector<AntChannel> antChannels;

    // Utworzenie początkowych procesów mrówek
    for (int i = 1; i <= start; ++i) {
        int antSocket[2];

        if (socketpair(AF_UNIX, SOCK_SEQPACKET, 0, antSocket) == -1) {
            perror("socketpair");
            continue;
        }

        pid_t pid = Ant_born(i, antPipe, antSocket);

        if (pid == -1) {
            close(antSocket[0]);
            continue;
        }

        if (pgid == 0) {
            pgid = pid; //pierwsza mrowka zostaje liderem i kazda kolejna nalezy do grupy pgid
        }

        if (setpgid(pid, pgid) == -1) {
            perror("setpgid");
        }

        processes.push_back(pid);

        antChannels.push_back({i,pid,antSocket[0]});
    }

    // Uruchomienie tunnel
    pid_t TunnelPid = StartTunnel(tunnelPipeOut, antChannels);
    close(tunnelPipeOut[1]);
    for (const auto& ant : antChannels) {
        close(ant.fd);
    }

    // Utworzenie procesu krolowej
    pid_t queenPid = Queen_born(queenPipe[0], queenPipe[1], antPipe[1], antPipe[0], queenOutPipe[0], queenOutPipe[1], pgid);
    close(queenPipe[0]);
    close(queenOutPipe[1]);   // main tylko czyta od krolowej
        if (queenPid == -1) {
        close(antPipe[0]);
        close(antPipe[1]);
        close(tuiPipe[0]);
        close(tuiPipe[1]);
        close(queenPipe[0]);
        close(queenPipe[1]);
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
        message_to_queen(population, granary_volume, food, max_population, queenPipe[1], laid_seen);



        do {
            pollResult = poll(potoki, 3, 100);
        } while (pollResult == -1 && errno == EINTR);

        if (pollResult == -1) {
            Error(ErrorType::ERROR_POLL, ErrorSource::SOURCE_MAIN_ANTHILL,
                "Blad funkcji poll",errno);
        }

        for (int i = 0; i < 3; i++) {
            if (potoki[i].revents & POLLIN) {
                switch (i) {
                    //wiadomosc od Ant
                    case 0: {
                        ssize_t bytesReadAnt = read(antPipe[0], bufferAnt, sizeof(bufferAnt) - 1);
                        if (bytesReadAnt > 0) {
                            messageAnt = messageFromAnt(bufferAnt, pendingAnt, bytesReadAnt, population, food);
                        }
                        break;
                    }


                    // Wiadomosc od krolowej
                    case 1: {
                        ssize_t bytesReadQueen = read(queenOutPipe[0], bufferQueen, sizeof(bufferQueen) - 1 );
                        if (bytesReadQueen > 0) {
                            messageQueen = messageFromQueen(bufferQueen,pendingQueen,bytesReadQueen,food,eggs,laid_seen, is_queen_alive);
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
        condition_to_tui(tuiPipe[1], is_queen_alive, population, granary_volume, food, eggs, num_of_tun);

        message_to_tunnel(tunnelPipeIn[1], granary_volume);

        if (shutdown_started){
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
            }
        }
    }
    close(tuiToMain[0]);
    close(queenPipe[1]);
    close(queenOutPipe[0]);
    close(antPipe[0]);
    close(tuiPipe[1]);


    // Oczekiwanie na zakonczenie mrowek
    for (pid_t pid : processes) {
        int childStatus;

        while (waitpid(pid, &childStatus, 0) == -1) {
            if (errno == EINTR) {
                continue;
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



    std::cout << "Wszystkie procesy zakonczone.\n";
    fclose(fileLog);
    return 0;
}
























//--------------------------(funkcje)----------------------------------//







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



pid_t StartTunnel(int tunnelPipeOut[2], const std::vector<AntChannel>& ants) {
    pid_t pid = fork();

    if (pid == -1) {
        Error(
            ErrorType::ERROR_FORK,
            ErrorSource::SOURCE_MAIN_ANTHILL,
            "Blad tworzenia procesu tunnel",
            errno
        );
        return -1;
    }

    if (pid == 0) {
        // Tunnel nie czyta z pipe'a do main.
        close(tunnelPipeOut[0]);

        std::string path = ExeDir() + "/tunnel";

        // Argumenty przekazywane do programu tunnel.
        std::vector<std::string> arguments;

        arguments.push_back(path);
        arguments.push_back(std::to_string(tunnelPipeOut[1]));

        for (const auto& ant : ants) {
            arguments.push_back(
                std::to_string(ant.id) + ":" +
                std::to_string(ant.pid) + ":" +
                std::to_string(ant.fd)
            );
        }

        // Przygotowanie tablicy argv dla execv.
        std::vector<char*> argv;
        for (auto& arg : arguments) {
            argv.push_back(arg.data());
        }
        argv.push_back(nullptr);
        execv(path.c_str(), argv.data());
        Error(
            ErrorType::ERROR_EXEC,
            ErrorSource::SOURCE_MAIN_ANTHILL,
            "Blad uruchomienia procesu tunnel",
            errno
        );
        _exit(1);
    }

    return pid;
}


//----------------------(tworzenie procesu krolowej)-------------------//
pid_t Queen_born(int readFd, int writeFd, int antWriteFd, int antPipeReadFd,int outReadFd, int outWriteFd, pid_t pgid) {
    pid_t pid = fork();

    //obsluga bledu
    if (pid == -1) { 
        Error(ErrorType::ERROR_FORK, ErrorSource::SOURCE_MAIN_ANTHILL, 
        "Blad uruchomienia procesu Queen",errno); 
        return -1;
    }

    if (pid == 0) {
        close(writeFd);
        close(antPipeReadFd);
        close(outReadFd);
        std::string fd = std::to_string(readFd);
        std::string antFd = std::to_string(antWriteFd);
        std::string outFd = std::to_string(outWriteFd);
        std::string pgidStr = std::to_string(pgid);
        std::string path = ExeDir() + "/ant_queen";

        execl(path.c_str(), "ant_queen",
            fd.c_str(), antFd.c_str(), outFd.c_str(),
            pgidStr.c_str(),
            static_cast<char*>(nullptr));

        Error(ErrorType::ERROR_EXEC, ErrorSource::SOURCE_MAIN_ANTHILL,
        "Blad uruchomienia ant_queen",errno);
        _exit(1);
    }

    return pid;
}


//--------------------( Tworzenie procesu mrowki )--------------------//
pid_t Ant_born(int i, int antPipe[2], int antSocket[2]) {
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

    // Proces potomny: mrówka
    if (pid == 0) {
        // Mrówka nie potrzebuje końca socketu należącego do tunnel.
        close(antSocket[0]);
        // Mrówka nie czyta z antPipe.
        close(antPipe[0]);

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

        close(antPipe[1]);

        // Przygotowanie argumentów dla programu ant.
        std::string antId = std::to_string(i);
        std::string socketFd = std::to_string(antSocket[1]);
        std::string antPath = ExeDir() + "/ant";

        execl(
            antPath.c_str(),
            "ant",
            antId.c_str(),
            socketFd.c_str(),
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
    // Rodzic zachowuje antSocket[0], ponieważ przekaże go tunnel.
    // Zamykamy koniec należący do mrówki.
    close(antSocket[1]);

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
        close(writeFd);
        close(commandReadFd);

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


std::string messageFromQueen(char buffer[256], std::string& pending, ssize_t bytesRead, int& food, int& eggs, int& laid_seen, bool& is_queen_alive){
    std::string events;

    pending.append(buffer, bytesRead);
    std::size_t pos;

    while ((pos = pending.find('\n')) != std::string::npos) {
        std::string event = pending.substr(0, pos);
        pending.erase(0, pos + 1);

        std::string type = event.substr(0, event.find(' '));

        if (type == "QUEEN_ALIVE") {
            continue;   // nie idzie do TUI ani do logu
        }
        else if (type == "EGG_LAID") {
            eggs++;
            laid_seen++;
            food -= 10;
        }
        else if (type == "EGG_HATCHED") {
            eggs--;
        }
        else if (type == "QUEEN_DEAD") {
            is_queen_alive = false;
        }
        events += event + "\n";
    }

    return events;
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
        if (type == "ANT_BORN") {
            population++;
        }
        else if (type == "ANT_DEAD") {
            population--;
        }
        else if (type == "FOOD_FOUND") {
            food++;
        }
        // --- od krolowej ---
        else if (type == "ANTS_ALIVE") {
            continue;   // tylko budzi main - nie idzie do TUI ani do logu
        }
        events += event + "\n";
    }

    return events;
}






std::string messageFromTui(char buffer[256],std::string& pending, ssize_t bytesRead, pid_t queenPid,pid_t tuiPid, pid_t pgid){
    std::string events;
    
    pending.append(buffer, bytesRead);
    std::size_t pos;

    while ((pos = pending.find('\n')) != std::string::npos) {
        std::string event = pending.substr(0, pos);
        pending.erase(0, pos + 1);

        // type = pierwsze slowo z TEJ linii
        std::string typeTui = event.substr(0, event.find(' '));

        
        if (typeTui == "QUIT") {
            //zatrzymanie symulacji zapoczatkowane sygnalem sigusr2 do procesow potomnych ant_queen i tui
            kill(-pgid, SIGUSR2); //sygnal zakonczenia pracy dla wszystkich procesow z grupy pgid (mrowki)
            if (kill(queenPid, SIGUSR2) == -1) { 
                perror("kill SIGUSR2");
            }
            shutdown_started = true;
        }
        else if (typeTui == "QUEEN_KILL") {
            //sigusr1 dla ant_queen oznacza zatrzymanie procesu ant_queen
            if (kill(queenPid, SIGUSR1) == -1) { 
                perror("kill SIGUSR1");
            }
        }
        else if (typeTui == "ANT_KILL") {
            int number;

            if (sscanf(event.c_str(), "ANT_KILL %d", &number) == 1) {

                //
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

//---------------(funkcja przekazujaca wartosci condition do tui)------------------//
void condition_to_tui(int tuiWriteFd, int queen, int pop,
                 int gran, int food, int eggs, int tun) {
    std::string message =
        "CONDITION " + 
        std::to_string(queen) + " " +
        std::to_string(pop) + " " +
        std::to_string(gran) + " " +
        std::to_string(food) + " " +
        std::to_string(eggs) + " " +
        std::to_string(tun) + "\n";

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
            //obsluga bledu
            Error(ErrorType::ERROR_WRITE, ErrorSource::SOURCE_MAIN_ANTHILL,
            "Blad wysylania danych condition do TUI",errno);
            break;
        }
    }
}

void message_to_queen(int population, int granary_volume,
                      int food, int max_population, int queenWriteFd, int laid_seen) {

    std::string message =
        std::to_string(population) + " " +
        std::to_string(granary_volume) + " " +
        std::to_string(food) + " " +
        std::to_string(max_population) + " " +
        std::to_string(laid_seen) + "\n";
    size_t sent = 0;

    while (sent < message.size()) {
        ssize_t bytes = write(
            queenWriteFd,
            message.data() + sent,
            message.size() - sent
        );

        if (bytes > 0) {
            sent += bytes;
        }
        else if (bytes == -1 && errno == EINTR) {
            continue;
        }

        else {
            //obsluga bledu
            Error(ErrorType::ERROR_WRITE, ErrorSource::SOURCE_MAIN_ANTHILL,
            "Blad wysylania danych do procesu queen",errno);
            break;
        }
    }
}


void close_simulation(pid_t pgid, pid_t queenPid, pid_t tuiPid,std::vector<pid_t> processes ){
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

    // Gdy mrówki i królowa zakończyły pracę
    if (ants_finished && queen_finished && !tui_finished) {
        kill(tuiPid, SIGUSR2);
        tui_finished = true;
    }
}

//---------------(funkcja przekazujaca wartosc granary_volume do tunnel)------------------//
void message_to_tunnel(int tunWriteFd, int granary_volume) {

    std::size_t sent = 0;
    while (sent < sizeof(granary_volume)) {
        ssize_t bytesWritten = write(tunWriteFd, &granary_volume, sizeof(granary_volume));

        if (bytesWritten > 0) {
            sent += static_cast<std::size_t>(bytesWritten);
        }
        else if (bytesWritten == -1 && errno == EINTR) {
            continue;
        }
        else {
            Error(ErrorType::ERROR_WRITE,
                  ErrorSource::SOURCE_MAIN_ANTHILL,
                  "Blad wysylania danych condition do tunnel",
                  errno);
            break;
        }
    }
}