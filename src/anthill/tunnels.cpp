#include <iostream>
#include <string>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <unistd.h>
#include <sys/types.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <cerrno>

#include <ctime>

#include "../common/error_handler/error_handler.hpp"

// typy komunikatow wysylanych do mrowek
const int GO_INSIDE = 1;
const int GO_OUTSIDE = 2;

//globalna flaga running
bool running = true;

//globalne flagi otwartosci tuneli
bool tunnel1_open = true;
bool tunnel2_open = true;
bool tunnel3_open = true;

int open_tunnels = 3;

int pending_ants_in = 0;
int pending_ants_out = 0;

struct Tunnels{
    bool tunnel_open = 1;
    bool open_in = 0; //1 = ruch do srodka, 0 ruch na zewnatrz
    bool tunnel_empty = 0; //0 oznacza pusty, 1 oznacza ze sa mrowki wewnatrz
    bool move_stop = 0; //okresla czy zatrzymany jest ruch w tunelu dla wchodzacych mrowek

};

struct Wait_Ants {
    std::vector<pid_t> wait_inside;   // id mrowek czekajacych w srodku
    std::vector<pid_t> wait_outside;  // id mrowek czekajacych na zewnatrz
};

// sygnal zawalenia tunelu
void sig_handler1(int){
    if ((tunnel1_open + tunnel2_open + tunnel3_open) > 1){
        int index = rand() % 3;
        switch (index) {
            case 0:
                tunnel1_open = false;
                open_tunnels--;
                break;

            case 1:
                tunnel2_open = false;
                open_tunnels--;
                break;

            case 2:
                tunnel3_open = false;
                open_tunnels--;
                break;
        }
    }
    return;
}

// sygnal zakonczenia procesu
void sig_handler2(int){
    running = false;
    return;
}

void MessageFromAnt(char buffer[], ssize_t bytesRead, std::string& pending, Wait_Ants& waiting);
void MessageToAnt(pid_t ant_id, int message_type);
void MessageFromMain(int fd, int granary_volume);


void tunnel1(){
    return;
}
void tunnel2(){
    return;
}
void tunnel3(){
    return;
}





int main(int argc, char* argv[]){

    if (argc < 2) {
        Error(ErrorType::ERROR_ARGUMENT, ErrorSource::SOURCE_TUNNEL,
        "Blad przekazywanych danych z main do Tunnel",errno);
        return 1;
    }
    int tunWriteFd = atoi(argv[1]);

    // SIGUSR1 i SIGUSR2
    struct sigaction sig1;
    struct sigaction sig2;
    memset(&sig1, 0, sizeof(sig1));
    memset(&sig2, 0, sizeof(sig2));
    sig1.sa_handler = sig_handler1;
    sig2.sa_handler = sig_handler2;
    sigemptyset(&sig1.sa_mask);
    sigemptyset(&sig2.sa_mask);
    sigaction(SIGUSR1, &sig1, NULL);
    sigaction(SIGUSR2, &sig2, NULL);

    srand(time(NULL)); //dla funkcji sigusr1


    int granary_free_space = 0;

    std::string pending;
    Wait_Ants waiting;
    char buffer[256];

    struct pollfd pfd;
    pfd.fd = STDIN_FILENO;   // skad przychodza komunikaty od mrowek - do zmiany
    pfd.events = POLLIN;

    Tunnels tunnel1;
    Tunnels tunnel2;
    Tunnels tunnel3;

    double ant_pending_ratio = 0;
    int index = 0;

    while (running) {
        int ret = poll(&pfd, 1, -1);
        if (ret < 0) {
            continue; // np. przerwane sygnalem
        }
        MessageFromMain(tunWriteFd, granary_free_space);
        if (pfd.revents & POLLIN) {
            ssize_t bytesRead = read(pfd.fd, buffer, sizeof(buffer));
            if (bytesRead <= 0) {
                running = false;
            }
            else {
                MessageFromAnt(buffer, bytesRead, pending, waiting);
            }
        }




        if(tunnel1_open){
            tunnel1.open_in = 0;
        }
        else if(tunnel2_open){
            tunnel2.open_in = 0;
        }
        else if(tunnel3_open){
            tunnel3.open_in = 0;
        }

        // ant_pending_ratio oznacza stosunek pomiedzy czekajacymi na zewnatrz a wewnatrz
        ant_pending_ratio = (pending_ants_out / pending_ants_in);
        index = rand() % 3;

        if (granary_free_space < 0){ //eawkuacja
            tunnel1.open_in = 0;
            tunnel2.open_in = 0;
            tunnel3.open_in = 0;
        }
        else {
            if ((tunnel1.open_in + tunnel2.open_in + tunnel3.open_in ) + ant_pending_ratio  < 2.80 ){ //znacznie wiecej w mrowisku
                if      (tunnel1.open_in) tunnel1.open_in = 0, tunnel1.move_stop = 1;
                else if (tunnel2.open_in) tunnel2.open_in = 0, tunnel2.move_stop = 1;
                else if (tunnel3.open_in) tunnel3.open_in = 0, tunnel3.move_stop = 1;
            }
            else if (ant_pending_ratio >= 1.20){ // znacznie wiecej na zewnatrz
                if      (!tunnel1.open_in) tunnel1.open_in = 1, tunnel1.move_stop = 1;
                else if (!tunnel2.open_in) tunnel2.open_in = 1, tunnel2.move_stop = 1;
                else if (!tunnel3.open_in) tunnel3.open_in = 1, tunnel3.move_stop = 1;
            }
        }

    }
    return 0;
}






















// Odbior: parsuje bufor, wyciaga pelne linie w formacie
// "ANT_IDLE_IN <id>" albo "ANT_IDLE_OUT <id>"
void MessageFromAnt(char buffer[], ssize_t bytesRead, std::string& pending, Wait_Ants& waiting) {
    pending.append(buffer, bytesRead);

    std::size_t pos;
    while ((pos = pending.find('\n')) != std::string::npos) {
        std::string event = pending.substr(0, pos);
        pending.erase(0, pos + 1);

        std::size_t space = event.find(' ');
        if (space == std::string::npos) {
            continue; // brak id, ignorujemy
        }

        std::string type = event.substr(0, space);
        pid_t ant_id = atoi(event.substr(space + 1).c_str());

        if (type == "ANT_IDLE_IN") {
            waiting.wait_inside.push_back(ant_id);
            pending_ants_in++;
        }
        else if (type == "ANT_IDLE_OUT") {
            waiting.wait_outside.push_back(ant_id);
            pending_ants_out++;
        }
    }
}




// Wysylanie: do konkretnej mrowki (po jej id) leci GO_INSIDE albo GO_OUTSIDE.
// Zalozenie: kazda mrowka ma swoje FIFO /tmp/ant_<id> - to mozna pozniej zmienic.
void MessageToAnt(pid_t ant_id, int message_type) {
    std::string text;
    if (message_type == GO_INSIDE) {
        text = "GO_INSIDE\n";
    }
    else if (message_type == GO_OUTSIDE) {
        text = "GO_OUTSIDE\n";
    }
    else {
        return; // nieznany typ
    }

    char path[64];
    snprintf(path, sizeof(path), "/tmp/ant_%d", (int)ant_id);

    int fd = open(path, O_WRONLY | O_NONBLOCK);
    if (fd < 0) {
        perror("open");
        return;
    }
    if (write(fd, text.c_str(), text.size()) < 0) {
        perror("write");
    }
    close(fd);
}

void MessageFromMain(int fd, int granary_volume) {

    ssize_t bytesWritten = write(fd, &granary_volume, sizeof(granary_volume));

    if (bytesWritten == -1 && errno == EINTR) {
        MessageFromMain(fd, granary_volume);
    }
    else if (bytesWritten != sizeof(granary_volume)) {
        Error(ErrorType::ERROR_WRITE,
            ErrorSource::SOURCE_MAIN_ANTHILL,
            "Blad wysylania danych condition do tunnel",
            errno);
    }
}
