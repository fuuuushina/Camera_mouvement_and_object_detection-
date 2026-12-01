#!/bin/bash

for h in 25 50 100 200; do
    gcc -O2 -DN_HID=$h main.c load_mnist.c -o main_h$h -lm
done

# epsilon
for eps in 0.05 0.1 0.3 0.5 1.0; do
    echo "epsilon = $eps"
    ./main_h100 $eps 0.015 | grep "Base de test"
    sleep 1
done

# seuil
for s in 0.05 0.03 0.02; do
    echo "seuil = $s"
    ./main_h100 0.1 $s | grep "Base de test"
    sleep 1
done

# neurones caches
for h in 25 50 200; do
    echo "N_HID = $h"
    ./main_h$h 0.1 0.015 | grep "Base de test"
    sleep 1
done

# repetabilite (en dernier pour garder la config de reference dans confusion.csv)
for i in 1 2 3 4 5; do
    echo "lancement $i"
    ./main_h100 0.1 0.015 | grep "Base de test"
    sleep 1
done

gnuplot -c comparer.gp "courbes/eps0.1_seuil0.015_hid100_*.csv" fig_repetabilite.png "Repetabilite"
gnuplot -c comparer.gp "courbes/eps*_seuil0.015_hid100_*.csv | sort -t_ -k1,1 -u" fig_epsilon.png "Influence de epsilon"
gnuplot -c comparer.gp "courbes/eps0.1_seuil*_hid100_*.csv | sort -t_ -k2,2 -u" fig_seuil.png "Influence du seuil"
gnuplot -c comparer.gp "courbes/eps0.1_seuil0.015_hid*_*.csv | sort -t_ -k3,3 -u" fig_neurones.png "Influence du nombre de neurones caches"
gnuplot tracer.gp