#pragma once
#include <cerrno>   // errno (uzywany jako domyslny argument Error)

enum class ErrorType {
    ERROR_OK,
    ERROR_FILE_NOT_FOUND,
    ERROR_PIPE,
    ERROR_DUP2,
    ERROR_FORK,
    ERROR_EXEC,
    ERROR_WRITE,
    ERROR_READ,
    ERROR_WAITPID,
    ERROR_ARGUMENT,
    ERROR_PARSE,
    ERROR_BUFFER_OVERFLOW,
    ERROR_POLL,
    ERROR_CLOCK,
    ERROR_PGID,
    ERROR_SOCKET,
    ERROR_SYSTEM,
    ERROR_UNKNOWN
};

enum class ErrorSource {
    SOURCE_OK,
    SOURCE_ANT,
    SOURCE_MAIN_ANTHILL,
    SOURCE_TUI,
    SOURCE_ANT_QUEEN,
    SOURCE_TUNNEL,
    SOURCE_UNOKNOWN
};

void Error(ErrorType error, ErrorSource source, const char* comment, int systemError = errno);

// Sprawdza wynik funkcji systemowej: przy -1 zglasza blad (perror + error.log).
// ESRCH (proces juz nie istnieje) to przy zamykaniu normalna sytuacja.
template <typename T>
T check(T result, ErrorSource source, const char* name) {
    if (result == -1 && errno != ESRCH) {
        Error(ErrorType::ERROR_SYSTEM, source, name, errno);
    }
    return result;
}
