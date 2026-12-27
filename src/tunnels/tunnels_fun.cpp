
#include <iostream>
#include <string>
#include <cerrno>
#include <cstring>
#include <cstdlib>

#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>

#include "../common/error_handler/error_handler.hpp"
#include "../common/shared_memory/shared_memory.hpp"

#include "tunnels.hpp"

// --------------------------------------------------
// SYGNALY
// --------------------------------------------------

void sig_handler1(int) {
    // Rezerwa na obsluge zawalenia tunelu.
}

void sig_handler2(int) {
    running = 0;
}

// --------------------------------------------------
// WYSYLANIE WIADOMOSCI DO MROWKI
// --------------------------------------------------

void MessageToAnt(int fd, const std::string& message) {

    ssize_t result = send(
        fd,
        message.data(),
        message.size(),
        MSG_NOSIGNAL
    );

    // mrowka mogla wlasnie zakonczyc dzialanie (quit, ant_kill): to nie jest blad
    if (result == -1 && errno != EPIPE && errno != ECONNRESET) {
        Error(ErrorType::ERROR_WRITE, ErrorSource::SOURCE_TUNNEL, "send do Ant", errno);
    }
}

// --------------------------------------------------
// ODBIERANIE WIADOMOSCI OD MROWKI
// --------------------------------------------------

static long next_queue_nr = 0;
static time_t direction_since[NUM_TUNNELS] = {0};
static time_t closed_since = 0;

void MessageFromAnt(AntConnection& ant, const char* buffer, ssize_t bytesRead) {
    std::string message(buffer, static_cast<size_t>(bytesRead));

    if (message.rfind("FOOD_FOUND", 0) == 0 && ant.place == Place::OUTSIDE) {
        sscanf(message.c_str(), "FOOD_FOUND %d", &ant.id);
        ant.place = Place::WAIT_IN;
        ant.since = time(NULL);
        ant.queue_nr = next_queue_nr++;
    }
}

// --------------------------------------------------
// KONIEC PRZEJSCIA I KONIEC WYLADUNKU
// --------------------------------------------------

void MoveAnts(std::vector<AntConnection>& ants) {
    time_t now = time(NULL);

    for (AntConnection& ant : ants) {
        bool passed = now - ant.since >= TUNNEL_TRAVEL_SEC;

        if (ant.place == Place::TUNNEL_IN && passed) {
            // dopiero teraz jedzenie jest w mrowisku
            P_food();
            *food += FOOD_PER_ANT;
            V_food();

            std::cout << "FOOD_DELIVERED ant " << ant.id << '\n' << std::flush;
            ant.place = Place::GRANARY;
            ant.tunnel = -1;
            ant.leave_at = now + GRANARY_MIN_SEC
                         + rand() % (GRANARY_MAX_SEC - GRANARY_MIN_SEC + 1);
        }
        else if (ant.place == Place::GRANARY && now >= ant.leave_at) {
            ant.place = Place::WAIT_OUT;
            ant.queue_nr = next_queue_nr++;
        }
        else if (ant.place == Place::TUNNEL_OUT && passed) {
            ant.place = Place::OUTSIDE;
            ant.tunnel = -1;
            MessageToAnt(ant.fd, "GO_OUTSIDE");
        }
    }
}

// --------------------------------------------------
// EWAKUACJA (po osunieciu ziemi)
// --------------------------------------------------

void Evacuate(std::vector<AntConnection>& ants) {
    int inside = 0;
    for (const AntConnection& ant : ants) {
        if (ant.place == Place::GRANARY) inside++;
    }

    for (AntConnection& ant : ants) {
        if (inside <= *granary_volume) break;

        if (ant.place == Place::GRANARY) {
            ant.place = Place::WAIT_OUT;
            ant.queue_nr = -1;     // wychodzi pierwsza
            inside--;
            std::cout << "EVACUATE ant " << ant.id << '\n' << std::flush;
        }
    }
}

// --------------------------------------------------
// ZA DLUGIE CZEKANIE
// --------------------------------------------------

static bool AllTunnelsClosed() {
    for (int i = 0; i < NUM_TUNNELS; i++) {
        if (GetTunnel(i)->tunnel_open) return false;
    }
    return true;
}

void RemoveWaitingTooLong(std::vector<AntConnection>& ants) {
    time_t now = time(NULL);

    if (AllTunnelsClosed() && closed_since == 0) {
        closed_since = now;
    }
    bool buried = closed_since != 0 && now - closed_since >= COLLAPSE_END_SEC;

    for (AntConnection& ant : ants) {
        bool too_long = ant.place == Place::WAIT_IN && now - ant.since >= TUNNEL_MAX_WAIT_SEC;
        bool inside = ant.place == Place::GRANARY || ant.place == Place::WAIT_OUT;

        if (too_long || (buried && inside)) {
            MessageToAnt(ant.fd, "TIMEOUT");   // mrowka konczy dzialanie
            ant.place = Place::OUTSIDE;
        }
    }
}

// --------------------------------------------------
// STEROWANIE RUCHEM W TUNELACH
// --------------------------------------------------

// indeks mrowki, ktora czeka najdluzej (-1 = nikt nie czeka)
static int OldestWaiting(const std::vector<AntConnection>& ants, Place place) {
    int best = -1;
    for (size_t i = 0; i < ants.size(); i++) {
        if (ants[i].place == place && (best == -1 || ants[i].queue_nr < ants[best].queue_nr)) {
            best = static_cast<int>(i);
        }
    }
    return best;
}

// czy w danym kierunku ktos moze teraz wejsc do tunelu
static bool SomeoneCanGo(const std::vector<AntConnection>& ants, bool go_in) {
    if (!go_in) {
        return OldestWaiting(ants, Place::WAIT_OUT) != -1;
    }
    // zajete miejsca: mrowki w srodku i te, ktore juz ida do srodka
    int taken = 0;
    for (const AntConnection& ant : ants) {
        if (ant.place == Place::GRANARY || ant.place == Place::WAIT_OUT ||
            ant.place == Place::TUNNEL_IN) {
            taken++;
        }
    }
    return taken < *granary_volume && OldestWaiting(ants, Place::WAIT_IN) != -1;
}

bool ControlTunnels(std::vector<AntConnection>& ants) {
    bool changed = false;
    time_t now = time(NULL);

    for (int i = 0; i < NUM_TUNNELS; i++) {
        Tunnel* t = GetTunnel(i);

        t->ants_count = 0;
        for (const AntConnection& ant : ants) {
            if (ant.tunnel == i) t->ants_count++;
        }
        t->tunnel_empty = t->ants_count > 0;

        if (!t->tunnel_open) continue;    // zawalony: nikt nowy nie wchodzi

        bool other = !t->open_in;

        // kierunek mozna zmienic tylko w pustym tunelu
        if (t->ants_count == 0) {
            if (SomeoneCanGo(ants, other) && (t->move_stop || !SomeoneCanGo(ants, t->open_in))) {
                t->open_in = other;
                changed = true;
                direction_since[i] = now;
            }
            t->move_stop = false;
        }
        // druga strona czeka: przestan wpuszczac, zeby tunel sie oproznil
        else if (!t->move_stop && SomeoneCanGo(ants, other)) {
            bool other_served = false;
            for (int j = 0; j < NUM_TUNNELS; j++) {
                Tunnel* u = GetTunnel(j);
                if (u->tunnel_open && (u->open_in == other) != u->move_stop) {
                    other_served = true;
                }
            }
            changed = changed || !other_served || now - direction_since[i] >= DIRECTION_SEC;
            t->move_stop = !other_served || now - direction_since[i] >= DIRECTION_SEC;
        }

        // wpuszczanie mrowek
        while (!t->move_stop && t->ants_count < MAX_CAPACITY && SomeoneCanGo(ants, t->open_in)) {
            int index = OldestWaiting(ants, t->open_in ? Place::WAIT_IN : Place::WAIT_OUT);
            AntConnection& ant = ants[index];

            ant.place = t->open_in ? Place::TUNNEL_IN : Place::TUNNEL_OUT;
            ant.tunnel = i;
            ant.since = now;
            t->ants_count++;
            changed = true;

            if (t->open_in) {
                MessageToAnt(ant.fd, "GO_INSIDE");
            }
            std::cout << (t->open_in ? "TUNNEL_ENTER ant " : "TUNNEL_EXIT ant ")
                      << ant.id << " T" << i + 1 << '\n' << std::flush;
        }
    }

    int inside = 0;
    for (const AntConnection& ant : ants) {
        if (ant.place == Place::GRANARY || ant.place == Place::WAIT_OUT) inside++;
    }
    *granary_ants = inside;
    return changed;
}

// ile milisekund mozna spac do najblizszego terminu (-1 = tylko na zdarzenie)
int NextTimeoutMs(const std::vector<AntConnection>& ants) {
    time_t now = time(NULL);
    time_t next = 0;

    auto consider = [&](time_t deadline) {
        if (deadline > now && (next == 0 || deadline < next)) {
            next = deadline;
        }
    };

    for (const AntConnection& ant : ants) {
        if (ant.place == Place::TUNNEL_IN || ant.place == Place::TUNNEL_OUT) {
            consider(ant.since + TUNNEL_TRAVEL_SEC);
        } else if (ant.place == Place::WAIT_IN) {
            consider(ant.since + TUNNEL_MAX_WAIT_SEC);
        } else if (ant.place == Place::GRANARY) {
            consider(ant.leave_at);
        }
    }
    for (int i = 0; i < NUM_TUNNELS; i++) {
        consider(direction_since[i] + DIRECTION_SEC);
    }
    if (closed_since != 0) {
        consider(closed_since + COLLAPSE_END_SEC);
    }

    return next == 0 ? -1 : static_cast<int>(next - now) * 1000 + 10;
}
