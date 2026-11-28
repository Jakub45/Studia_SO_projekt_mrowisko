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

#include <signal.h> //sigusr

volatile sig_atomic_t stop = 0; //flaga zakonczenia programu (SIGUSR2)

using namespace std;
using namespace std::this_thread;
using namespace std::chrono;

std::string ant_names[] = {
    "Paul", "Josh", "Billy", "John", "Mike", "Alex", "Jack", "Tom",
    "Harry", "Charlie", "Sam", "Ben", "Luke", "Ryan", "Jake", "Matt",
    "Nick", "Chris", "Adam", "David", "James", "Robert", "Kevin", "Brian",
    "Eric", "Mark", "Daniel", "Andrew", "Jason", "Brandon", "Tyler", "Dylan",
    "Ethan", "Noah", "Liam", "Oliver", "Oscar", "Henry", "George", "Leo",
    "Max", "Felix", "Simon", "Peter", "Scott", "Steve", "Tony", "Patrick",
    "Frank", "Bruce", "Kyle", "Sean", "Trevor", "Cody", "Jesse", "Aaron",
    "Nathan", "Caleb", "Connor", "Mason", "Logan", "Hunter", "Austin", "Blake",
    "Derek", "Garrett", "Jeremy", "Justin", "Keith", "Marcus", "Phillip", "Roger",
    "Spencer", "Zach", "Andy", "Bobby", "Danny", "Eddie", "Freddy", "Jimmy",
    "Johnny", "Kenny", "Larry", "Mickey", "Ricky", "Ronnie", "Sammy", "Terry",
    "Tommy", "Walter", "Wayne", "Alan", "Arthur", "Albert", "Arnold", "Bernard",
    "Calvin", "Clarence", "Curtis", "Dennis", "Douglas", "Edwin", "Eugene", "Gerald",
    "Gordon", "Harold", "Howard", "Jeffrey", "Leonard", "Martin", "Norman", "Raymond",
    "Russell", "Stanley", "Victor", "Vincent", "Wojtek", "Jakub", "Mateusz", "Kacper",
    "Bartek", "Tomek", "Michal", "Pawel", "Piotr", "Krzysiek", "Grzesiek", "Maciek",
    "Szymon", "Adrian", "Damian", "Dawid", "Filip", "Marcel", "Kuba", "Przemek",
    "Lukasz", "Rafal", "Sebastian", "Patryk", "Artur", "Norbert", "Igor", "Borys",
    "Franek", "Staszek", "Carlos", "Diego", "Miguel", "Javier", "Alejandro", "Kenji",
    "Hiro", "Akira", "Ren", "Yuki", "Takumi", "Satoshi", "Haruto", "Dmitri",
    "Viktor", "Nikolai", "Sergei", "Alexei", "Hans", "Klaus", "Otto", "Fritz",
    "Pierre", "Louis", "Hugo", "Marco", "Luca", "Enzo", "Andre", "Rafael",
    "Bruno", "Thiago", "Pablo", "Ghost", "Shadow", "Reaper", "Viper", "Falcon",
    "Wolf", "Raven", "Sniper", "Blazer", "Frost", "Venom", "Phantom", "Spectre",
    "Havoc", "Raptor", "Zero", "Nova", "Ace", "Clutch", "Pixel", "Nox",
    "Hex", "Zed", "Turbo", "Bonk", "Potato", "LagMaster", "Headshot", "Smoke",
    "Flash", "RushB", "EcoKing", "BotBarry", "Dusty", "Sneaky", "OneTap", "NoScope",
    "FragBoy", "Critical", "Wrench", "Mrowczyk", "AntMan", "QueenBee", "TinyTank", "Bugsy"
};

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
    int ant_lifetime = 20;
};

int random_generator(std::mt19937& gen, int min, int max) {
    std::uniform_int_distribution<int> dist(min, max);
    return dist(gen);
}

std::string random_ant_name(std::mt19937& gen) {
    int count = sizeof(ant_names) / sizeof(ant_names[0]);
    int index = random_generator(gen, 0, count - 1);
    return ant_names[index];
}

int ant_foraging(std::mt19937& gen) {
    int k = random_generator(gen, 1, 4); //losowosc znalezienia
    int time = random_generator(gen, 3,10); //losowosc czasu szukania
    struct timespec req = {time, 0};
    nanosleep(&req, nullptr); //czekaj time sekund (nanosleep pozwala zatrzymac sen w przypadku SIGUSR2)
    if (!stop){ //sprawdzenie flagi (SIGUSR2)
        if (k % 4 == 0) {
            return 1; // znaleziono pozywienie
        }
        return 0; // nie znaleziono pozywienia
    }
    return 0;
}

void sig_handler2(int sig){
    if (sig == SIGUSR2) {
        stop = 1;
    }
}


void sendMessage(int tunnelFd, const std::string& message) {
    send(tunnelFd, message.data(), message.size(), 0);
    cout << message << '\n' << flush;
}

std::string messageFromTunnel(char buffer[256], std::string& pending, ssize_t bytesRead) {
    std::string events;

    pending.append(buffer, bytesRead);
    std::size_t pos;

    while ((pos = pending.find('\n')) != std::string::npos) {
        std::string event = pending.substr(0, pos);
        pending.erase(0, pos + 1);

        std::string type = event.substr(0, event.find(' '));

        // --- od tunnel ---
        if (type == "GO_INSIDE") {
            //JESZCZE NIC
        }
        else if (type == "GO_OUTSIDE") {
            //JESZCZE NIC
        }
        events += event + "\n";
    }

    return events;
}



bool awaiting(int tunnelFd, Ant& ant) {
    struct pollfd pfd;
    pfd.fd = tunnelFd;
    pfd.events = POLLIN;

    while (!stop && ant.ant_idle) {
        int result = poll(&pfd, 1, 30000);

        if (result == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            return false;
        }

        if (result == 0) {
            continue;
        }
        if (pfd.revents & (POLLHUP | POLLERR | POLLNVAL)) {
            return false;
        }
        if (pfd.revents & POLLIN) {
            char buffer[256];
            ssize_t bytesRead = recv(tunnelFd, buffer, sizeof(buffer), 0);
            if (bytesRead <= 0) {
                return false;
            }
            std::string message(buffer, bytesRead);
            if (message == "GO_OUTSIDE") {
                ant.ant_idle = false;
                return true;
            }
            if (message == "GO_INSIDE") {
                ant.ant_idle = true;
            }
        }
    }
    return false;
}

int main(int argc, char* argv[]) {
    //SIGUSR2 konczace proces
    struct sigaction sig2 = {0};
    sig2.sa_handler = sig_handler2;
    sigemptyset(&sig2.sa_mask);
    sigaction(SIGUSR2, &sig2, NULL);


    std::random_device rd;
    std::mt19937 gen(rd());

    if (argc < 3) {
        //obsluga bledu
        Error(ErrorType::ERROR_ARGUMENT, ErrorSource::SOURCE_ANT, 
        "Blad przekazania argumentow do Ant",errno);
        return 1;
    }

    Ant ant;
    ant.ant_id = std::to_string(std::stoi(argv[1]));
    int tunnelFd = std::stoi(argv[2]);

    ant.ant_name = random_ant_name(gen);

    cout << "ANT_BORN " << ant.ant_id << ", " << ant.ant_name << ", rodzi sie!" << '\n' << flush;

    //poszukiwanie jedzenia az do smierci
    while (ant.ant_lifetime > 0) {
        int found = ant_foraging(gen);
        if (stop){ //jesli SIGUSR2 ustawi stop na 1, zakonczy program
            // Komunikat dla procesu nadrzednego przez stdout.
            cout << "ANT_DEAD " << ant.ant_name << '\n' << flush;
            return 0;
        }

        if (found == 1) {
            sendMessage(tunnelFd, "FOOD_FOUND " + ant.ant_id);
            sleep(random_generator(gen, 1, 8));
            ant.ant_idle = true;
            sendMessage(tunnelFd, "IDLE " + ant.ant_id);
            awaiting(tunnelFd, ant);

            if (stop) {
                break;
            }

            ant.ant_lifetime--;
        }
    }
    if (ant.ant_lifetime == 0){
        // Komunikat dla procesu nadrzednego przez stdout.
        cout << "ANT_DEAD " << ant.ant_name << '\n' << flush;
        return 0;
    }

    return 1;
}