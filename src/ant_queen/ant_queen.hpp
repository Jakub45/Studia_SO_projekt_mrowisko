
#pragma once

#include <string>
#include <csignal>
#include <ctime>
#include <sys/types.h>

// Globalne flagi
extern volatile sig_atomic_t running;
extern volatile sig_atomic_t close_simulation;

struct EggData {
    bool is_active;
    int id;
    struct timespec birth_time;
};

void sig_handler1(int);
void sig_handler2(int);

std::string ExeDir();
EggData egg_incubator(int x);
pid_t Ant_born(int i, int antWriteFd, pid_t pgid = 0);

bool egg_ready(EggData egg, int incubation_time);



