# gnuplot tracer.gp

set datafile separator ","
set terminal pngcairo size 900,600

# courbe d'apprentissage
set output "courbe_apprentissage.png"
set multiplot layout 2,1
set grid

set ylabel "Err"
plot "courbe_apprentissage.csv" every ::1 using 1:2 with lines lw 2 lc "red" notitle

set xlabel "Iterations"
set ylabel "Bonnes reponses (%)"
set yrange [0:100]
set key bottom right
plot "courbe_apprentissage.csv" every ::1 using 1:3 with lines lw 2 lc "blue" notitle, \
     96 with lines dt 2 lc "gray" title "96 %"

unset multiplot

# matrice de confusion
set output "confusion.png"
unset grid
set xlabel "Chiffre predit"
set ylabel "Chiffre reel"
set xrange [-0.5:9.5]
set yrange [9.5:-0.5]
set xtics 1
set ytics 1
set palette defined (0 "white", 1 "steelblue")

plot "confusion.csv" matrix rowheaders columnheaders with image notitle, \
     "" matrix rowheaders columnheaders using 1:2:(sprintf("%d", $3)) with labels notitle