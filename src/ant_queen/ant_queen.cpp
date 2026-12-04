#include <iostream>
#include <string>
#include <vector>
#include <cerrno>
#include <cstring>
#include <cstdlib>
#include <csignal> //sigusr
#include <unistd.h>
#include <sys/wait.h>
#include <poll.h>
#include <signal.h> //sigusr

#include "../common/error_handler/error_handler.hpp" //obsluga bledow
#include "../common/shared_memory/shared_memory.hpp" // klucze do pamieci wspoldzielonej
#include "ant_queen.hpp"

volatile sig_atomic_t running = 1;
volatile sig_atomic_t close_simulation = 0;

int *food = nullptr;
int *eggs = nullptr;
int *population = nullptr;
int *granary_volume = nullptr;

int main(int argc, char* argv[]) {
    if (argc < 4) {
        Error(ErrorType::ERROR_ARGUMENT, ErrorSource::SOURCE_ANT_QUEEN,
        "Blad przekazywanych danych z main do Ant_Queen",errno);
        return 1;
    }

    //pamiec wspoldzielona
    init_share_mem(&food, 0,SHM_FOOD);
    init_share_mem(&population, 0,SHM_POP);
    init_share_mem(&eggs, 0, SHM_EGGS);
    init_share_mem(&granary_volume, 0, SHM_GRANARY);

    //SIGUSR1
    struct sigaction sig1 = {};
    struct sigaction sig2 = {};
    
    sig1.sa_handler = sig_handler1;
    sig2.sa_handler = sig_handler2;

    sigemptyset(&sig1.sa_mask);
    sigemptyset(&sig2.sa_mask);
    sigaction(SIGUSR1, &sig1, NULL);
    sigaction(SIGUSR2, &sig2, NULL);

    int antWriteFd  = atoi(argv[1]);      // tylko dla Ant_born (stdout mrowek)
    int outWriteFd  = atoi(argv[2]);      // komunikaty krolowej do main
    pid_t pgid = atoi(argv[3]);           //grupa mrowek

    int num_of_egg = 11;


    std::vector<EggData> egg_data;

    //glowna petla programu
    while (running) {
        if(close_simulation == 1){
            running = false;
            break;
        }
        
        // czekaj maksymalnie 500 ms na dane od main
        /*
        struct pollfd pfd;
        pfd.fd = queenReadFd;
        pfd.events = POLLIN;
        pfd.revents = 0;
        //int ret = poll(&pfd, 1, 500);
        */
        P(sem_gran_vol);
        bool granary_ok = egg_data.size() < static_cast<size_t>(*granary_volume);
        V(sem_gran_vol);

        bool population_ok;
        P(sem_population);
        population_ok = *population < MAX_POPULATION;
        V(sem_population);

        bool eggs_ok;
        P(sem_eggs);
        eggs_ok = *eggs < MAX_POPULATION;
        V(sem_eggs);

        if (granary_ok && population_ok && eggs_ok) {
            P(sem_food);

            bool food_ok = *food >= 10;
            if (food_ok) {
                *food -= 10;
            }

            V(sem_food);

            if (food_ok) {
                egg_data.push_back(egg_incubator(num_of_egg));
                num_of_egg++;

                P(sem_eggs);
                (*eggs)++;
                V(sem_eggs);

                send_to_anthill(outWriteFd, "EGG_LAID\n");
            }
        }

        
        // sprawdzenie, czy jakies jajko sie wyklulo
        for (size_t i = 0; i < egg_data.size(); ) {
            if (egg_ready(egg_data[i], 5)) { //zmiana z 30 sekund na 5 sekund
                pid_t antPid = Ant_born(egg_data[i].id, antWriteFd, pgid);
                P(sem_eggs);
                eggs--;
                V(sem_eggs);
                if (antPid != -1) {
                    setpgid(antPid, pgid); //przy bledzie fork nie wolno wolac setpgid(-1, ...)
                    egg_data.erase(egg_data.begin() + i);
                    send_to_anthill(outWriteFd, "EGG_HATCHED\n");
                }
                else {
                    i++;
                }
            }
            else {
                i++;
            }
        }

        // posprzataj WSZYSTKIE zakonczone procesy mrowek (zeby nie zostawaly zombie)
        pid_t result;
        while ((result = waitpid(-1, NULL, WNOHANG)) > 0) {
            // zebrano jedna mrowke, probuj nastepna
        }

        if (result == -1 && errno != EINTR && errno != ECHILD) {
            Error(ErrorType::ERROR_WAITPID, ErrorSource::SOURCE_ANT_QUEEN,
                "Blad waitpid czyszczacy procesy mrowek", errno );
        }   
    }
    

    send_to_anthill(outWriteFd, "QUEEN_DEAD\n");
    is_queen_alive = false;
    return 0;
}