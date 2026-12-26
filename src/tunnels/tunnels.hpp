
#pragma once

#include <string>
#include <vector>
#include <csignal>
#include <sys/types.h>

#include <ctime>

// gdzie jest mrowka
enum class Place {
    OUTSIDE,      // na zewnatrz
    WAIT_IN,      // czeka na wejscie
    TUNNEL_IN,    // idzie do srodka
    GRANARY,      // wyladowuje jedzenie
    WAIT_OUT,     // czeka na wyjscie
    TUNNEL_OUT    // idzie na zewnatrz
};

struct AntConnection {
    int fd;
    int id;
    Place place;
    int tunnel;        // numer tunelu 0..2, -1 = poza tunelem
    long queue_nr;     // kolejnosc w kolejce (mniejszy = czeka dluzej)
    time_t since;      // od kiedy czeka albo idzie
    time_t leave_at;   // koniec wyladunku
};

extern volatile sig_atomic_t running;

void sig_handler1(int sig);
void sig_handler2(int sig);

void MessageFromAnt(AntConnection& ant, const char* buffer, ssize_t bytesRead);

void MessageToAnt(int fd, const std::string& message);

void MoveAnts(std::vector<AntConnection>& ants);
void Evacuate(std::vector<AntConnection>& ants);
void RemoveWaitingTooLong(std::vector<AntConnection>& ants);
bool ControlTunnels(std::vector<AntConnection>& ants);  // true = cos sie zmienilo
int NextTimeoutMs(const std::vector<AntConnection>& ants);
