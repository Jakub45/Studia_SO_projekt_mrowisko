#include <ncurses.h> //tui

#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <vector>
#include <cstring>  // strncpy, strtok
#include <iostream> //flush

#include <signal.h> //sigusr

#include "tui.hpp"

void sig_handler1(int){
    return;
    //pusty
}
void sig_handler2(int){
    //SIGUSR2
    close_simulation = 1;
}


//-( Wypisuje ostatnie "rows" linii z historii (starsze sie przewijaja). )-------//
void draw_lines(WINDOW* w, const std::vector<std::string>& lines, int rows) {
    int width = getmaxx(w);
    int start = 0;

    if ((int)lines.size() > rows) {
        start = (int)lines.size() - rows;
    }

    for (int i = start; i < (int)lines.size(); i++) {
        mvwprintw(w, i - start, 0, "%.*s", width, lines[i].c_str());
    }
}

void send_cmd(int fd, const std::string& msg) {
    size_t sent = 0;
    while (sent < msg.size()) {
        ssize_t n = write(fd, msg.data() + sent, msg.size() - sent);
        if (n > 0) sent += n;
        else if (n == -1 && errno == EINTR) continue;
        else break;
    }
}

