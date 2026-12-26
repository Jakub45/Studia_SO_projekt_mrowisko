# Studia_SO_projekt_mrowisko
Ant Colony Simulation – Project for the Operating Systems course

## Uruchomienie
    cmake -S . -B build && cmake --build build && cd build && ./anthill
Logi: `../logs/logs.log` i `../logs/error.log` (katalog tworzy sie sam). Ustawienia: `src/common/config.hpp`.

## Przyroda (z drugiego terminala, w katalogu build)
    ./przyroda rozbudowa | osuniecie | zawalenie <1-3>

## Testy
| test | ustawienie / czynnosc | oczekiwany wynik |
|---|---|---|
| kierunki i pojemnosc | MAX_CAPACITY 2 | `python3 sprawdz_log.py logs.log 2`: 0 bledow |
| zakleszczenie | 7 x `./przyroda osuniecie` (K=1) | mrowki nadal przechodza |
| czekanie Tc | MAX_CAPACITY 1 | ANT_TIMEOUT po 60 s, brak zombie |
| wszystkie wejscia | zawalenie 1, 2, 3 | po 30 s ginie krolowa, spichlerz pusty |
| sprzatanie | quit, Ctrl+Q, kill -INT | brak procesow, `ipcs` puste |
