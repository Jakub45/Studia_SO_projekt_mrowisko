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

int main(int argc, char* argv[]) {
    if (argc < 5) {
        Error(ErrorType::ERROR_ARGUMENT, ErrorSource::SOURCE_ANT_QUEEN,
        "Blad przekazywanych danych z main do Ant_Queen",errno);
        return 1;
    }

    //SIGUSR1
    struct sigaction sig1 = {};
    struct sigaction sig2 = {};
    
    sig1.sa_handler = sig_handler1;
    sig2.sa_handler = sig_handler2;

    sigemptyset(&sig1.sa_mask);
    sigemptyset(&sig2.sa_mask);
    sigaction(SIGUSR1, &sig1, NULL);
    sigaction(SIGUSR2, &sig2, NULL);

    int queenReadFd = atoi(argv[1]);
    int antWriteFd  = atoi(argv[2]);      // tylko dla Ant_born (stdout mrowek)
    int outWriteFd  = atoi(argv[3]);      // komunikaty krolowej do main
    pid_t pgid = atoi(argv[4]);           //grupa mrowek

    char buffer[MSG_BUF_SIZE];
    int buf_len = 0;
    char line[MSG_BUF_SIZE];

    init_share_mem(&food,SHM_FOOD);
    init_share_mem(&population,SHM_POP);
    init_share_mem(&eggs,SHM_EGGS);

    int granary_volume = 0;
    int max_population = 0;
    int num_of_egg = 11;

    int laid_seen = 0;   // z komunikatu main

    std::vector<EggData> egg_data;

    //glowna petla programu
    while (running) {
        if(close_simulation == 1){
            running = false;
            break;
        }
        
        // czekaj maksymalnie 500 ms na dane od main
        struct pollfd pfd;
        pfd.fd = queenReadFd;
        pfd.events = POLLIN;
        pfd.revents = 0;
        int ret = poll(&pfd, 1, 500);

        if (ret > 0) {
            int r = read_line(queenReadFd, buffer, &buf_len, line, sizeof(line));
            if (r == -2) {
                running = 0;
            }
            if (r == 1) {
                parse_message(line, population, &granary_volume, food, &max_population, &laid_seen);

                // wyczerp pozostale pelne linie - zostaje najnowszy stan
                while (memchr(buffer, '\n', buf_len) != NULL) {
                    if (read_line(queenReadFd, buffer, &buf_len, line, sizeof(line)) == 1) {
                        parse_message(line, population, &granary_volume, food, &max_population, &laid_seen);
                    }
                }
            }
            else if (r == 0) {
                running = false;
            }
        }
        else if (ret == 0) {
            // cisza przez 500 ms - daj znac main, ze zyjemy
            // (main odpowie wtedy swoim stanem)
            send_to_anthill(outWriteFd, "QUEEN_ALIVE\n");
        }
        else if (ret == -1) {
            if (errno == EINTR) {
                continue;
            }

            Error(
                ErrorType::ERROR_POLL,
                ErrorSource::SOURCE_ANT_QUEEN,
                "Blad oczekiwania na dane z potoku",
                errno
            );
            continue;
        }

        // zlozenie jaja: jest miejsce w wylegarni, miejsce w populacji i jedzenie
        // (food_effective uwzglednia jaja, o ktorych main jeszcze nie wie)
        int food_effective = *food - 1 * (num_of_egg - laid_seen); //zmiana z 10 na 1

        if ((int)egg_data.size() < granary_volume
            && *population < max_population
            && food_effective >= 1) { //zmiana z 10 na 1
            egg_data.push_back(egg_incubator(num_of_egg));
            num_of_egg++;
            send_to_anthill(outWriteFd, "EGG_LAID\n");
        }
        // sprawdzenie, czy jakies jajko sie wyklulo
        for (size_t i = 0; i < egg_data.size(); ) {
            if (egg_ready(egg_data[i], 5)) { //zmiana z 30 sekund na 5 sekund
                pid_t antPid = Ant_born(egg_data[i].id, antWriteFd, pgid);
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
    return 0;
}