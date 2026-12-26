#pragma once
#include <chrono>
#include <csignal>
#include <cstdio>
#include <string>
#include <vector>
#include <sys/types.h>



// Timer zamykania symulacji
extern std::chrono::steady_clock::time_point shutdown_timer_start;
extern bool shutdown_timer_started;

//zmienne globalne (dla main)
extern bool shutdown_started;
extern bool ants_finished;
extern bool queen_finished;
extern bool tui_finished;

extern std::vector<pid_t> ant_pids;   // wszystkie zywe mrowki (tez od krolowej)
extern volatile sig_atomic_t tunnel_to_close;   // -1 = brak zadania

int CreateTunnelSocket();
bool close_tunnel(int number);
int LockInstance();
extern volatile sig_atomic_t quit_signal;
void sig_handler_quit(int);
void check_all_tunnels_closed();
void sig_handler_tunnel(int, siginfo_t* info, void*);

std::string ExeDir();
int CreatePipe(int (&pipeFd)[2]);
pid_t StartTunnel(int listenFd, int antPipe[2]);
pid_t Queen_born(int antWriteFd, int antPipeReadFd,pid_t pgid);
pid_t Ant_born(int i, int antPipe[2],pid_t pgid);
pid_t StartTui(int readFd, int writeFd, int commandReadFd, int commandWriteFd);

void saveLogs(FILE* fileLog, const std::string& text);
void saveFooter(FILE* fileLog);

void event_to_tui(int tuiWriteFd, const std::string& event);

void condition_to_tui(int tuiWriteFd, int queen, int tun);
void message_to_queen(int population, int granary_volume, int food, int max_population, int queenWriteFd, int laid_seen);

void close_simulation(pid_t queenPid, pid_t tuiPid, std::vector<pid_t> processes, bool data_read);

std::string messageFromAnt(char buffer[256], std::string& pending, ssize_t bytesRead, int& population, int& food);
std::string messageFromTui(char buffer[256],std::string& pending, ssize_t bytesRead, pid_t queenPid, pid_t pgid);

void sig_handler1(int);
void sig_handler2(int);


