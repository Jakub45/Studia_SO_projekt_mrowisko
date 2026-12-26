#include <iostream>
#include <string>
#include <vector>
#include <cerrno>
#include <cstdlib>
#include <csignal>
#include <unistd.h>
#include <sys/wait.h>

#include "../common/error_handler/error_handler.hpp" //obsluga bledow
#include "../common/shared_memory/shared_memory.hpp" // klucze do pamieci wspoldzielonej
#include "ant_queen.hpp"

volatile sig_atomic_t running = 1;
volatile sig_atomic_t close_simulation = 0;

int main(int argc, char* argv[]) {
    //pamiec wspoldzielona
    init_share_mem(&food, 0,SHM_FOOD);
    init_share_mem(&population, 0,SHM_POP);
    init_share_mem(&eggs, 0, SHM_EGGS);
    init_share_mem(&granary_volume, 0, SHM_GRANARY);
    init_share_mem(&is_queen_alive, 0, SHM_QUEEN_ALIVE);

    if (argc < 3) {
        Error(ErrorType::ERROR_ARGUMENT, ErrorSource::SOURCE_ANT_QUEEN,
        "Blad przekazywanych danych z main do Ant_Queen",errno);
        *is_queen_alive = 0;
        return 1;
    }

    attach_semaphores();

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
    pid_t pgid = atoi(argv[2]);           //grupa mrowek

    int num_of_egg = STARTING_ANTS + 1;
    time_t last_lay = time(NULL);
    std::vector<EggData> egg_data;

    //glowna petla programu
    while (running) {
        if(*is_queen_alive == 0 || close_simulation == 1){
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
        // co LAY_INTERVAL_SEC krolowa sklada porcje jajek
        if (time(NULL) - last_lay >= LAY_INTERVAL_SEC) {
            last_lay = time(NULL);

            for (int i = 0; i < EGGS_PER_LAY; i++) {
                // miejsce w komorze legowej zalezy od pojemnosci mrowiska
                P(sem_gran_vol);
                int limit = *granary_volume * NEST_FACTOR;
                V(sem_gran_vol);
                if (limit > MAX_POPULATION) {
                    limit = MAX_POPULATION;
                }

                P(sem_population);
                bool place_ok = *population + static_cast<int>(egg_data.size()) < limit;
                V(sem_population);

                if (!place_ok) {
                    break;
                }

                P(sem_food);
                bool food_ok = *food >= FOOD_PER_EGG;
                if (food_ok) {
                    *food -= FOOD_PER_EGG;
                }
                V(sem_food);

                if (!food_ok) {
                    break;
                }

                egg_data.push_back(egg_incubator(num_of_egg));
                num_of_egg++;

                P(sem_eggs);
                (*eggs)++;
                V(sem_eggs);
            }
        }

        
        // sprawdzenie, czy jakies jajko sie wyklulo
        for (size_t i = 0; i < egg_data.size(); ) {
            if (egg_ready(egg_data[i], HATCH_SEC)) {
                pid_t antPid = Ant_born(egg_data[i].id, antWriteFd, pgid);
                P(sem_eggs);
                (*eggs)--;;
                V(sem_eggs);
                if (antPid != -1) {
                    setpgid(antPid, pgid); //przy bledzie fork nie wolno wolac setpgid(-1, ...)
                    egg_data.erase(egg_data.begin() + i);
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

        usleep(100000);   // bez tego petla zajmuje caly rdzen
    }

    *is_queen_alive = 0;
    return 0;
}