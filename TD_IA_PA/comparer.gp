# gnuplot -c comparer.gp "courbes/xxx*.csv" sortie.png "titre"

fichiers = system("ls " . ARG1)

set datafile separator ","
set terminal pngcairo size 1000,600 noenhanced
set output ARG2

set title ARG3
set xlabel "Iterations"
set ylabel "Bonnes reponses (%)"
set yrange [0:100]
set grid
set key bottom right

plot for [f in fichiers] f every ::1 using 1:3 with lines lw 2 title f[9:strlen(f)-4]