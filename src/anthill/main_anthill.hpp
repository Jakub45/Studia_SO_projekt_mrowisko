#pragma once
#include <chrono>



// Timer zamykania symulacji
extern std::chrono::steady_clock::time_point shutdown_timer_start;
extern bool shutdown_timer_started;

//zmienne globalne (dla main)
extern bool shutdown_started;
extern bool ants_finished;
extern bool queen_finished;
extern bool tui_finished;

//zmienne pamieci wspoldzielonej z innymi programami
extern int *food; 
extern int *eggs;
extern int *population;
extern int *granary_volume; //zmienna globalna granary_volume (aktualna pojemnosc spichlerza)

struct AntChannel {
    int id;
    pid_t pid;
    int fd;
};

std::string ExeDir();
int CreatePipe(int (&pipeFd)[2]);
pid_t StartTunnel(int tunnelPipeOut[2], int tunnelPipeIn[2], const std::vector<AntChannel>& ants);
pid_t Queen_born(int writeFd, int antWriteFd, int antPipeReadFd, int outReadFd, int outWriteFd, pid_t pgid);
pid_t Ant_born(int i, int antPipe[2],int antSocket[2],pid_t pgid);
pid_t StartTui(int readFd, int writeFd, int commandReadFd, int commandWriteFd);

void saveLogs(FILE* fileLog, const std::string& text);
void saveFooter(FILE* fileLog);

void event_to_tui(int tuiWriteFd, const std::string& event);

void condition_to_tui(int tuiWriteFd, int queen, int tun);
void message_to_queen(int population, int granary_volume, int food, int max_population, int queenWriteFd, int laid_seen);
void message_to_tunnel(int tunWriteFd, int granary_volume);

void close_simulation(pid_t queenPid, pid_t tuiPid, std::vector<pid_t> processes, bool data_read);

std::string messageFromQueen(char buffer[256], std::string& pending, ssize_t bytesRead, int& food, int& eggs, bool& is_queen_alive);
std::string messageFromAnt(char buffer[256], std::string& pending, ssize_t bytesRead, int& population, int& food);
std::string messageFromTui(char buffer[256],std::string& pending, ssize_t bytesRead, pid_t queenPid, pid_t pgid);

void sig_handler1(int);
void sig_handler2(int);


