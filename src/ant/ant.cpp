
#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <chrono>
#include <time.h>

#include <sys/socket.h>
#include <poll.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>

#include "../common/error_handler/error_handler.hpp"
#include "ant.hpp"
#include "../common/config.hpp"

#include <signal.h>

using namespace std;

volatile sig_atomic_t stop = 0;

std::vector<std::string> ant_names = {
    "Paul", "Josh", "Billy", "John", "Mike", "Alex",
    "Jack", "Tom", "Harry", "Charlie", "Sam", "Ben",
    "Luke", "Ryan", "Jake", "Matt", "Nick", "Chris",
    "Adam", "David", "James", "Robert", "Kevin", "Brian",
    "Eric", "Mark", "Daniel", "Andrew", "Jason", "Brandon",
    "Tyler", "Dylan", "Ethan", "Noah", "Liam", "Oliver",
    "Oscar", "Henry", "George", "Leo", "Max", "Felix",
    "Simon", "Peter", "Scott", "Steve", "Tony", "Patrick",
    "Wojtek", "Jakub", "Mateusz", "Kacper", "Bartek",
    "Tomek", "Michal", "Pawel", "Piotr", "Szymon",
    "Adrian", "Damian", "Filip", "Marcel", "Kuba",
    "Carlos", "Diego", "Miguel", "Javier", "Kenji",
    "Hiro", "Akira", "Yuki", "Dmitri", "Viktor",
    "Ghost", "Shadow", "Reaper", "Viper", "Falcon",
    "Wolf", "Raven", "Phantom", "Zero", "Nova",
    "Ace", "Pixel", "Turbo", "Bonk", "Mrowczyk",
    "AntMan", "Bugsy"
};

int main(int argc, char* argv[]) {

    struct sigaction sig2{};

    sig2.sa_handler = sig_handler2;

    sigemptyset(&sig2.sa_mask);

    check(sigaction(SIGUSR2, &sig2, nullptr), ErrorSource::SOURCE_ANT, "sigaction");

    std::random_device rd;

    std::mt19937 gen(rd());

    if (argc < 2) {

        Error(
            ErrorType::ERROR_ARGUMENT,
            ErrorSource::SOURCE_ANT,
            "Blad przekazania argumentow do Ant",
            errno
        );

        return 1;
    }

    Ant ant;

    ant.ant_id = std::to_string(std::stoi(argv[1]));

    int tunnelFd = connect_tunnel();
    if (tunnelFd == -1) {
        return 1;
    }

    ant.ant_name = random_ant_name(gen);

    ant.ant_lifetime = random_generator(gen, ANT_LIFE_MIN, ANT_LIFE_MAX);

    cout << "ANT_BORN "
         << ant.ant_id << ", "
         << ant.ant_name
         << ", rodzi sie! (pid " << getpid() << ")\n" << flush;

    while (ant.ant_lifetime > 0) {

        int found = ant_foraging(gen, tunnelFd);

        if (stop) {
            break;
        }

        if (found == 1) {

            cout << "FOOD_FOUND "
                 << ant.ant_name << '\n' << flush;

            sendMessage(
                tunnelFd,
                "FOOD_FOUND " + ant.ant_id
            );

            // o wejsciu, wyladunku i wyjsciu decyduje tunnel
            ant.ant_idle = true;

            bool released = awaiting(tunnelFd, ant);

            if (!released || stop) {
                break;
            }

            ant.ant_lifetime--;
        }
    }

    cout << "ANT_DEAD "
         << ant.ant_name
         << " (pid " << getpid() << ")\n" << flush;

    check(close(tunnelFd), ErrorSource::SOURCE_ANT, "close");

    return 0;
}
