
#include <iostream>
#include <string>
#include <cerrno>
#include <cstring>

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

    if (result == -1) {
        perror("MessageToAnt: send");
    }
    else if (static_cast<size_t>(result) != message.size()) {
        std::cerr << "MessageToAnt: niepelna wiadomosc\n";
    }
}

// --------------------------------------------------
// WIADOMOSC Z MAIN DO TUNNEL
// --------------------------------------------------

void MessageFromMain(int fd, int granary_volume) {

    ssize_t result;

    do {
        result = write(
            fd,
            &granary_volume,
            sizeof(granary_volume)
        );
    } while (result == -1 && errno == EINTR);

    if (result != sizeof(granary_volume)) {
        Error(
            ErrorType::ERROR_WRITE,
            ErrorSource::SOURCE_MAIN_ANTHILL,
            "Blad wysylania danych condition do tunnel",
            errno
        );
    }
}

// --------------------------------------------------
// ODBIERANIE WIADOMOSCI OD MROWKI
// --------------------------------------------------

void MessageFromAnt(
    int fd,
    int ant_id,
    const char* buffer,
    ssize_t bytesRead
) {

    if (bytesRead <= 0)
        return;

    std::string message(buffer, static_cast<size_t>(bytesRead));

    size_t space = message.find(' ');

    std::string type = (space == std::string::npos)
        ? message
        : message.substr(0, space);

    if (type == "FOOD_FOUND") {

        std::cout << "TUNNEL: FOOD_FOUND od Ant "
                  << ant_id << '\n';

        P_food();
        ++(*food);
        V_food();
    }

    else if (type == "IDLE") {

        std::cout << "TUNNEL: Ant "
                  << ant_id
                  << " oczekuje na wyjscie\n";

        MessageToAnt(fd, "GO_OUTSIDE");
    }
}
