#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <chrono>
#include <time.h>
#include <vector>
#include <sys/socket.h>
#include <poll.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>

#include "../common/error_handler/error_handler.hpp" // obsluga bledow
#include "ant.hpp"
#include <signal.h> //sigusr

using namespace std;
using namespace std::this_thread;
using namespace std::chrono;

volatile sig_atomic_t stop = 0;


std::vector<std::string> ant_names = {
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
            cout << "FOOD_FOUND " << ant.ant_name << '\n' << flush;
            /* //sekcja zwiazana z programem tunnel
            sendMessage(tunnelFd, "FOOD_FOUND " + ant.ant_id);
            sleep(random_generator(gen, 1, 8));
            ant.ant_idle = true;
            sendMessage(tunnelFd, "IDLE " + ant.ant_id);
            awaiting(tunnelFd, ant);
            */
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