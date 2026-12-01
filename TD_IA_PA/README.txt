compilation : clear ; gcc generate_noise.c -o generate -Wall


génère les fichiers bruités pour tester la généralisation

label : [val1]_[val2]_percent_noise_nb[val3].np

[val1] désigne la classe du motif : 0 ou 1
[val2] désigne le % de bruit :  de 1% à 49% de bruit de 2 en 2.
[val3] désigne le numéro du fichier : il y a 50 fichiers bruités par % de bruit.

.np est une extension arbitraire pour noise patern


