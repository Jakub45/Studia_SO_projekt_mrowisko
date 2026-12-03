#pragma once
#include <string>
#include <vector>
#include <csignal>
#include <sys/types.h>

// typy komunikatow wysylanych do mrowek
const int GO_INSIDE = 1;
const int GO_OUTSIDE = 2;

//globalna flaga running (definicje w tunnels.cpp - tu tylko deklaracje, inaczej "multiple definition")
extern bool running;

//globalne flagi otwartosci tuneli
extern bool tunnel1_open;
extern bool tunnel2_open;
extern bool tunnel3_open;

extern int open_tunnels;

extern int pending_ants_in;
extern int pending_ants_out;

struct Tunnels{
    bool tunnel_open = 1;
    bool open_in = 0; //1 = ruch do srodka, 0 ruch na zewnatrz
    bool tunnel_empty = 0; //0 oznacza pusty, 1 oznacza ze sa mrowki wewnatrz
    bool move_stop = 0; //okresla czy zatrzymany jest ruch w tunelu dla wchodzacych mrowek

};

struct Wait_Ants {
    std::vector<pid_t> wait_inside;   // id mrowek czekajacych w srodku
    std::vector<pid_t> wait_outside;  // id mrowek czekajacych na zewnatrz
};


void sig_handler1(int);
void sig_handler2(int);


void MessageFromAnt(char buffer[], ssize_t bytesRead, std::string& pending, Wait_Ants& waiting);
void MessageToAnt(pid_t ant_id, int message_type);
void MessageFromMain(int fd, int granary_volume);

void tunnel1();
void tunnel2();
void tunnel3();