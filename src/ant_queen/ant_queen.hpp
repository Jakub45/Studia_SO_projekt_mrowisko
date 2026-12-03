
#pragma once

#include <string>
#include <csignal>
#include <ctime>
#include <sys/types.h>

// Globalne flagi
extern volatile sig_atomic_t running;
extern volatile sig_atomic_t close_simulation;

// Wskaźniki do pamięci współdzielonej
extern int *food;
extern int *eggs;
extern int *population;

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

int read_line(int fd, char* buffer, int* buf_len,
              char* line, int line_size);

int parse_message(char* line, int* population,
                  int* granary_volume, int* food,
                  int* max_population, int* laid_seen);

bool egg_ready(EggData egg, int incubation_time);

void init_share_mem(int **variable, int key);
void send_to_anthill(int fd, const char* text);


