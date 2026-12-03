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

#include "tunnels.hpp"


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


void tunnel1(){
    return;
}
void tunnel2(){
    return;
}
void tunnel3(){
    return;
}
