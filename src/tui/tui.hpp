#pragma once
#include <csignal>
#include <string>
#include <vector>
#include <ncurses.h>
extern volatile sig_atomic_t close_simulation; //globalna flaga close (zamykanie symulacji) SIGUSR2

void sig_handler1(int);
void sig_handler2(int);

void draw_lines(WINDOW* w, const std::vector<std::string>& lines, int rows);
void send_cmd(int fd, const std::string& msg) ;

