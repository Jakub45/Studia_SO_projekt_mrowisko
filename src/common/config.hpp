#pragma once

//=================== USTAWIENIA SYMULACJI ===================
// Czasy w sekundach. Po zmianie trzeba przebudowac projekt.

//mrowki
#define STARTING_ANTS       200   // M
#define MAX_POPULATION      2000
#define ANT_LIFE_MIN        20     // ile razy mrowka przyniesie jedzenie
#define ANT_LIFE_MAX        30
#define SEARCH_MIN_SEC      3     // czas szukania jedzenia
#define SEARCH_MAX_SEC      10
#define FIND_CHANCE         25    // % szans na znalezienie

//mrowisko
#define STARTING_VOLUME     90    // K (ma byc K < M/2)
#define GRANARY_MIN_SEC     10    // czas wyladunku w spichlerzu
#define GRANARY_MAX_SEC     30

//tunele (sa 3)
#define NUM_TUNNELS         3
#define MAX_CAPACITY        40    // mrowek naraz w jednym tunelu
#define TUNNEL_TRAVEL_SEC   20    // przejscie przez tunel
#define TUNNEL_MAX_WAIT_SEC 60    // dluzsze czekanie na wejscie = smierc
#define DIRECTION_SEC       20    // po tym czasie tunel moze zmienic kierunek
#define MIN_OPEN_TUNNELS    1     // 0 = mozna zawalic wszystkie
#define COLLAPSE_END_SEC    30    // po zawaleniu wszystkich: po tym czasie gina

//krolowa
#define LAY_INTERVAL_SEC    5     // co ile sklada jajka
#define EGGS_PER_LAY        10
#define HATCH_SEC           5
#define FOOD_PER_EGG        10
#define FOOD_PER_ANT        1    // tyle jedzenia przynosi mrowka
#define NEST_FACTOR         3     // populacja max = pojemnosc * NEST_FACTOR
