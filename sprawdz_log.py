#!/usr/bin/env python3
"""Sprawdza w logu, czy w zadnym tunelu nie bylo ruchu w dwoch kierunkach naraz
i czy nie przekroczono przepustowosci. Sprawdza tylko OSTATNIA symulacje w pliku.
TUNNEL_LEFT (mrowka zabita w tunelu) zwalnia miejsce.
Uzycie: python3 sprawdz_log.py logs.log [MAX_CAPACITY] [TUNNEL_TRAVEL_SEC]"""
import re
import sys

plik = sys.argv[1]
pojemnosc = int(sys.argv[2]) if len(sys.argv) > 2 else 40
czas = int(sys.argv[3]) if len(sys.argv) > 3 else 20

tekst = open(plik).read().split("NEW SIMULATION")[-1]
wzor = re.compile(r"\[(\d+):(\d+):(\d+)\] : \[TUNNEL_(ENTER|EXIT|LEFT) ant (\d+) T(\d)\]")

czasy = re.findall(r"^\[(\d+):(\d+):(\d+)\]", tekst, re.M)
# ostatnie 3 s pomijamy: po quit mrowki gina w srodku tunelu i zwalniaja go od razu
koniec = max(int(g) * 3600 + int(m) * 60 + int(s) for g, m, s in czasy) - 3

tunele = {}
wejscia = 0
bledy = 0
for g, m, s, kierunek, mrowka, tunel in wzor.findall(tekst):
    t = int(g) * 3600 + int(m) * 60 + int(s)
    if t >= koniec:
        continue
    if kierunek == "LEFT":
        tunele[tunel] = [x for x in tunele.get(tunel, []) if x[2] != mrowka]
        continue
    # kto jeszcze jest w tym tunelu (1 s tolerancji, bo log ma dokladnosc 1 s)
    w_srodku = [x for x in tunele.get(tunel, []) if t - x[0] < czas - 1]
    if any(x[1] != kierunek for x in w_srodku):
        print(f"BLAD kierunku: T{tunel}, czas {g}:{m}:{s}, mrowka {mrowka}")
        bledy += 1
    w_srodku.append((t, kierunek, mrowka))
    if len(w_srodku) > pojemnosc:
        print(f"BLAD pojemnosci: T{tunel}, czas {g}:{m}:{s}, {len(w_srodku)} mrowek")
        bledy += 1
    tunele[tunel] = w_srodku
    wejscia += 1

print(f"sprawdzono przejsc: {wejscia}, bledow: {bledy}")
sys.exit(1 if bledy or not wejscia else 0)
