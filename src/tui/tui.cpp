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
#include "../common/error_handler/error_handler.hpp"
#include "../common/shared_memory/shared_memory.hpp" // klucze do pamieci wspoldzielonej

volatile sig_atomic_t close_simulation = 0;

//---------------------------------( MAIN )--------------------------------------//
int main(int argc, char* argv[]) {
    if (argc < 3) {
        return 1;
    }
    
    //pamiec wspoldzielona
    init_share_mem(&food, 0, SHM_FOOD);
    init_share_mem(&population, 0, SHM_POP);
    init_share_mem(&eggs, 0, SHM_EGGS);
    init_share_mem(&granary_volume, 0, SHM_GRANARY);
    init_share_mem(&is_queen_alive, 0, SHM_QUEEN_ALIVE);

    init_share_mem(&granary_ants, 0, SHM_GRANARY_ANTS);
    init_share_mem(&tunnel1, 0, SHM_TUN1);
    init_share_mem(&tunnel2, 0, SHM_TUN2);
    init_share_mem(&tunnel3, 0, SHM_TUN3);

    //SIGUSR1 i SIGUSR2
    struct sigaction sig1 = {};
    struct sigaction sig2 = {};
    sig1.sa_handler = sig_handler1;
    sig2.sa_handler = sig_handler2;
    sigemptyset(&sig1.sa_mask);
    sigemptyset(&sig2.sa_mask);
    check(sigaction(SIGUSR1, &sig1, NULL), ErrorSource::SOURCE_TUI, "sigaction");
    check(sigaction(SIGUSR2, &sig2, NULL), ErrorSource::SOURCE_TUI, "sigaction");



    int readFd = atoi(argv[1]);
    int cmdFd = atoi(argv[2]);

    // Pipe nieblokujacy, zeby read() nie zawieszal interfejsu.
    int flags = fcntl(readFd, F_GETFL, 0);
    check(fcntl(readFd, F_SETFL, flags | O_NONBLOCK), ErrorSource::SOURCE_TUI, "fcntl");

    initscr();
    raw();
    noecho();

    // Okna maja lacznie 50 wierszy x 122 kolumny. Przy mniejszym terminalu newwin()
    // zwraca NULL i TUI wychodzilo po cichu (main potem ginal na SIGPIPE).
    if (LINES < 50 || COLS < 122) {
        endwin();
        fprintf(stderr, "Terminal za maly: jest %dx%d, potrzeba min. 122x50 (kolumny x wiersze).\n", COLS, LINES);
        return 1;
    }

    // Okna glowne: newwin(wysokosc, szerokosc, y, x)
    WINDOW* win_event    = newwin(49, 60, 1, 1);
    WINDOW* win_info     = newwin(12, 60, 1, 62);
    WINDOW* win_kingdom  = newwin(8, 60, 13, 62);
    WINDOW* win_terminal = newwin(29, 60, 21, 62);

    if (!win_event || !win_info || !win_kingdom || !win_terminal) {
        endwin();
        return 1;
    }

    // Podokna na tresc (rozmiar okna minus ramka, pozycja 1,1 wzgledem rodzica).
    WINDOW* event_text    = derwin(win_event,    47, 58, 1, 1);
    WINDOW* info_text     = derwin(win_info,     10, 58, 1, 1);
    WINDOW* kingdom_text  = derwin(win_kingdom,   6, 58, 1, 1);
    WINDOW* terminal_text = derwin(win_terminal, 27, 58, 1, 1);

    if (!event_text || !info_text || !kingdom_text || !terminal_text) {
        endwin();
        return 1;
    }

    // Klawisze czytamy z okna terminal.
    keypad(terminal_text, TRUE);
    wtimeout(terminal_text, 100);

    char buffer[256];
    std::string received;

    std::vector<std::string> events;           // historia okna EVENT
    std::vector<std::string> terminal_lines;   // historia okna TERMINAL
    std::string input;                         // wpisywany tekst


    int number;
    bool running = true;
    while (running) {


        // Odbierz dane z main (czytaj az do opróżnienia pipe'a).
        ssize_t n;
        while ((n = read(readFd, buffer, sizeof(buffer))) > 0) {
            received.append(buffer, n);
        }
        if (n == 0) {
            running = false;               // main zamknal pipe
        }
        // n == -1 z EAGAIN = brak danych, to normalne

        // Przetwarzaj kazda kompletna linie.
        std::size_t pos;
        while ((pos = received.find('\n')) != std::string::npos) {
            std::string line = received.substr(0, pos);
            received.erase(0, pos + 1);

            std::string type = line;
            std::string payload;

            std::size_t space = line.find(' ');
            if (space != std::string::npos) {
                type    = line.substr(0, space);
                payload = line.substr(space + 1);
            }

            if (type == "EVENT") {
                events.push_back(payload);
            }
            else {
                terminal_lines.push_back(type + ": command not found");
            }
        }


        // Rysowanie.
        werase(win_event);
        werase(win_info);
        werase(win_kingdom);
        werase(win_terminal);

        box(win_event, 0, 0);
        box(win_info, 0, 0);
        box(win_kingdom, 0, 0);
        box(win_terminal, 0, 0);

        mvwprintw(win_event,    0, 2, " EVENT ");
        mvwprintw(win_info,     0, 2, " INFO ");
        mvwprintw(win_kingdom,  0, 2, " KINGDOM CONDITION ");
        mvwprintw(win_terminal, 0, 2, " TERMINAL ");

        // EVENT: cala historia.
        draw_lines(event_text, events, getmaxy(event_text));

        // INFO: staly tekst.
        mvwprintw(info_text, 0, 0, 
            "ANTHILL SIMULATION \n"
            "AVALIBLE COMMANDS:  \n"
            "quit              - wyjscie z aplikacji (poprawne). \n"
            "ctrl + Q          - wyjscie z aplikacji (awaryjne).\n"
            "queen_kill        - usmiercenie krolowej.\n"
            "ant_kill (number) - liczba mrowek do usmiercenia.\n"
            "anthill_expansion - Rozbudowa mrowiska (SIGUSR1).\n"
            "anthill_collapse  - osuniecie ziemi, -50%% (SIGUSR2).\n"
            "tunnel_collapse [nr] - zawalenie tunelu.\n"
        );

        // KINGDOM CONDITION
        mvwprintw(kingdom_text, 0, 0, "IS QUEEN ALIVE = %s",  *is_queen_alive ? "true" : "false");
        mvwprintw(kingdom_text, 1, 0, "ANT POPULATION = %d",  *population);
        mvwprintw(kingdom_text, 2, 0, "GRANARY VOLUME = %d (w srodku: %d)", *granary_volume, *granary_ants);
        mvwprintw(kingdom_text, 3, 0, "FOOD = %d",            *food);
        mvwprintw(kingdom_text, 4, 0, "EGGS = %d",            *eggs);
        wmove(kingdom_text, 5, 0);
        wprintw(kingdom_text, "TUNNELS:");
        for (int i = 0; i < NUM_TUNNELS; i++) {
            Tunnel* t = GetTunnel(i);
            if (!t->tunnel_open) {
                wprintw(kingdom_text, " [ZAWALONY]");
            }
            else {
                wprintw(kingdom_text, " [%s %d/%d]", t->open_in ? "IN" : "OUT",
                        t->ants_count, MAX_CAPACITY);
            }
        }

        // TERMINAL: historia + linia wpisywania w ostatnim wierszu.
        int th = getmaxy(terminal_text);
        int tw = getmaxx(terminal_text);

        draw_lines(terminal_text, terminal_lines, th - 1);

        std::string prompt = "> " + input;
        if ((int)prompt.size() > tw - 1) {
            prompt = prompt.substr(prompt.size() - (tw - 1));
        }
        mvwprintw(terminal_text, th - 1, 0, "%s", prompt.c_str());
        wmove(terminal_text, th - 1, (int)prompt.size());

        wrefresh(win_event);
        wrefresh(win_info);
        wrefresh(win_kingdom);
        wrefresh(win_terminal);       // ostatni, zeby kursor zostal w terminalu



        //jesli zakonczenie zostanie zainicjowane
        if (close_simulation ){                
            terminal_lines.push_back("simulation closed for 5 seconds");
            werase(win_terminal);
            box(win_terminal, 0, 0);
            draw_lines(terminal_text, terminal_lines, getmaxy(terminal_text) - 1);
            wrefresh(win_terminal);

            sleep(5);
            running = false;
            break;
        }

        // Klawisze.
        int key = wgetch(terminal_text);

        if (key == 17) {                                    // Ctrl+Q
            running = false;
        }
        //komunikacja z main_anthill
        else if (key == '\n' || key == '\r' || key == KEY_ENTER) {
            if (!input.empty()) {
                terminal_lines.push_back("> " + input);
                if (input == "quit") {
                    send_cmd(cmdFd, "QUIT\n");
                }
                else if (input == "queen_kill") {
                    send_cmd(cmdFd, "QUEEN_KILL\n");
                }
                else if (input.rfind("ant_kill", 0) == 0) {
                    int end = 0;
                    if (sscanf(input.c_str(), "ant_kill %d%n", &number, &end) == 1 &&
                        end == static_cast<int>(input.size()) && number > 0 &&
                        number <= MAX_POPULATION) {
                        send_cmd(cmdFd, "ANT_KILL " + std::to_string(number) + "\n");
                    } else {
                        terminal_lines.push_back("uzycie: ant_kill N (1-" +
                                                 std::to_string(MAX_POPULATION) + ")");
                    }
                }
                else if (input == "anthill_expansion") {
                    check(kill(getppid(), SIGUSR1), ErrorSource::SOURCE_TUI, "kill");
                }
                else if (input == "anthill_collapse") {
                    check(kill(getppid(), SIGUSR2), ErrorSource::SOURCE_TUI, "kill");
                }
                else if (input.rfind("tunnel_collapse", 0) == 0) {
                    int end = 0;
                    union sigval value;
                    value.sival_int = 0;   // bez numeru: pierwszy otwarty
                    bool ok = input == "tunnel_collapse" ||
                        (sscanf(input.c_str(), "tunnel_collapse %d%n", &number, &end) == 1 &&
                         end == static_cast<int>(input.size()) &&
                         number >= 1 && number <= NUM_TUNNELS);
                    if (ok) {
                        if (input != "tunnel_collapse") value.sival_int = number;
                        check(sigqueue(getppid(), SIGRTMIN, value), ErrorSource::SOURCE_TUI, "sigqueue");
                    } else {
                        terminal_lines.push_back("uzycie: tunnel_collapse [1-" +
                                                 std::to_string(NUM_TUNNELS) + "]");
                    }
                }
                else {
                    terminal_lines.push_back("command not found");
                }
                input = "";
            }
        }
        else if (key == KEY_BACKSPACE || key == 127 || key == 8) {
            if (!input.empty()) {
                input.erase(input.size() - 1);
            }
        }
        else if (key >= 32 && key <= 126) {
            input += (char)key;
        }
    }

    delwin(event_text);
    delwin(info_text);
    delwin(kingdom_text);
    delwin(terminal_text);

    delwin(win_event);
    delwin(win_info);
    delwin(win_kingdom);
    delwin(win_terminal);

    check(close(readFd), ErrorSource::SOURCE_TUI, "close");
    endwin();

    return 0;
}