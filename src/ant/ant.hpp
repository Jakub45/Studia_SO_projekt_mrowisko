#pragma once
#include <csignal>
#include <string>
#include <random>
#include <sys/types.h>
#include <vector>
extern volatile sig_atomic_t stop; //flaga zakonczenia programu (SIGUSR2)
extern std::vector<std::string> ant_names;

enum class Ant_status {
    ANT_BORN = 0,
    ANT_DEAD = 1,
    FOOD_FOUND = 2,
};


struct Ant {
    Ant_status ant_status = Ant_status::ANT_BORN;
    std::string ant_id;
    std::string ant_name;
    bool ant_idle = false;
    int ant_capacity = 10;
    int ant_lifetime = 4;
};

int random_generator(std::mt19937& gen, int min, int max);
std::string random_ant_name(std::mt19937& gen);
int ant_foraging(std::mt19937& gen);
void sig_handler2(int sig);
void sendMessage(int tunnelFd, const std::string& message);
std::string messageFromTunnel(char buffer[256], std::string& pending, ssize_t bytesRead);
bool awaiting(int tunnelFd, Ant& ant);