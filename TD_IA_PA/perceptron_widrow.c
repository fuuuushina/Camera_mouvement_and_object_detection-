#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <time.h>
#include <math.h>

int X_0[48];
int X_1[48];
float W[48];
int Yd[2];
int learn[2][48];
float teta = 0.5;
float epsilon = 0.01;
float biais;
FILE *zero;
FILE *un;
DIR *dossier;

void lecture_fichier(int X[48], FILE *fichier){
    char buff;
    int i = 0;

    while (i < 48 && fscanf(fichier, "%c", &buff) == 1){
        if (buff == '\n' || buff == '\r') {
            continue; 
        }
        if (buff == '.'){ 
            X[i] = 0; 
            i++; 
        }
        else if (buff == '*'){ 
            X[i] = 1; 
            i++; 
        }
    }
}


void print_tab(int X[48]){

    for (int i = 0; i < 48; i++){
        printf("%d", X[i]);
    }
};


float random_init(float min, float max){
    return ((float)rand() / RAND_MAX) * (max - min) + min;
}


void random_choice(int X_0[48], int X_1[48], int learn[2][48]){

    int random_index = rand() % 2;

    if (random_index == 0){
        for (int i = 0; i < 48; i++){
            learn[0][i] = X_0[i];
            learn[1][i] = X_1[i];
        }
        Yd[0] = 0;
        Yd[1] = 1;

    } else {
        for (int i = 0; i < 48; i++){
            learn[0][i] = X_1[i];
            learn[1][i] = X_0[i];
        }
        Yd[0] = 1;
        Yd[1] = 0;
    }
}


float Poti(int X[48], float W[48]){

    float pot = 0.0;

    for (int i = 0; i < 48; i++){
        pot += X[i] * W[i];
    }
    pot += biais; 
    printf("Potentiel: %f\n", pot);
    return pot;
};


int prediction(float pot, float teta){

    int Y;

    if (pot < teta){
        Y = 0;
        printf("Prediction: 0\n");
    } else {
        Y = 1;
        printf("Prediction: 1\n");
    }
    return Y;
}


void apprentissage(int learn[2][48], float W[48], float epsilon, int Yd[2], float teta){

    float erreur_totale;
    int epoch = 0;
    int max_epoques = 50000; 

    FILE *f_dat = fopen("erreurs.dat", "w");
    if (f_dat == NULL) {
        printf("Erreur d'ouverture du fichier erreurs.dat\n");
        return;
    }

    do {
        erreur_totale = 0.0;
        epoch++;
        random_choice(X_0, X_1, learn);

        for(int i = 0; i < 2; i++){
            float pot = Poti(learn[i], W);
            
            
            float delta = Yd[i] - pot;
            
            
            erreur_totale += (delta * delta);

            
            for(int j = 0; j < 48; j++){
                W[j] += epsilon * delta * learn[i][j];
            }
            biais += epsilon * delta;
            
        }

        // On écrit l'époque et l'erreur totale dans le fichier
        fprintf(f_dat, "%d %f\n", epoch, erreur_totale);

    } while (erreur_totale > 0.001 && epoch < max_epoques); 

    printf("\nApprentissage terminé en %d époques. Erreur finale = %f\n", epoch, erreur_totale);
    printf("Biais: %f\n", biais);

    printf("\nPoids appris :\n");
    for (int i = 0; i < 48; i++) {
        printf("W[%d] = %f\n", i, W[i]);
    }
    
    fclose(f_dat);
}


void evaluer_bruit(char chemin_dossier[], int classe_attendue, char nom_fichier_dat[]) {
    DIR *dossier = opendir(chemin_dossier);
    struct dirent *entree;

    if (dossier == NULL) return;

    int total[51] = {0};
    int erreurs[51] = {0};

    while ((entree = readdir(dossier)) != NULL) {
        int classe, niveau_bruit, id;
        if (sscanf(entree->d_name, "%d_%d_percent_noise_nb%d", &classe, &niveau_bruit, &id) == 3) {
            
            char chemin[1024];
            snprintf(chemin, sizeof(chemin), "%s/%s", chemin_dossier, entree->d_name);
            FILE *fichier = fopen(chemin, "r");
            if (fichier == NULL) continue;

            int X[48] = {0};
            lecture_fichier(X, fichier);
            fclose(fichier);

            float pot = Poti(X, W);
            int Y = (pot < teta) ? 0 : 1;

            total[niveau_bruit]++;
            if (Y != classe_attendue) erreurs[niveau_bruit]++;
        }
    }
    closedir(dossier);

    // Sauvegarde dans le fichier spécifié en paramètre
    FILE *f_dat = fopen(nom_fichier_dat, "w");
    for (int i = 1; i <= 50; i++) {
        if (total[i] > 0) {
            float pct = ((float)erreurs[i] / total[i]) * 100.0;
            fprintf(f_dat, "%d %.2f\n", i, pct);
        }
    }
    fclose(f_dat);
    printf("Fichier '%s' genere !\n", nom_fichier_dat);
}

int main(void)
{
    srand(time(NULL));

      zero = fopen("0.txt", "r");

    if (zero == NULL)
    {
        printf("Erreur ouverture fichier\n");
        return 1;
    }

    un = fopen("1.txt", "r");

    if (un == NULL)
    {
        printf("Erreur ouverture fichier\n");
        return 1;
    }




    lecture_fichier(X_0, zero);
    lecture_fichier(X_1, un);

    for(int i = 0; i < 48; i++){
        W[i] = random_init(-1.0, 1.0);
        //printf("%d: %f\n", i, W[i]);
    }
    float norme = 0;
    for (int i = 0; i < 48; i++) norme += W[i] * W[i];
        norme = sqrt(norme);
    for (int i = 0; i < 48; i++) W[i] /= norme;
        float biais = random_init(-1.0, 1.0);

    random_choice(X_0, X_1, learn);
    
    /*
    for (int i = 0; i < 10; i++){
        printf("%d: %d\n", i, learn[0][i]);
    }
    */
    print_tab(learn[0]);
    


    //print_tab(X_0);
    //print_tab(X_1);
    apprentissage(learn, W, epsilon, Yd, teta);
    printf("Biais: %f\n", biais);
    float pot = Poti(learn[0], W);
    prediction(pot, teta);
    evaluer_bruit("0_with_noise/0_with_noise", 0, "erreur_bruit_0.dat");
    evaluer_bruit("1_with_noise/1_with_noise", 1, "erreur_bruit_1.dat");
    

//gnuplot -p -e "set title 'Taux d erreur en fonction du bruit'; set xlabel 'Niveau de bruit (%)'; set ylabel 'Pourcentage d erreurs (%)'; set grid; plot 'erreur_bruit_0.dat' with linespoints lw 2 title 'Classe 0', 'erreur_bruit_1.dat' with linespoints lw 2 title 'Classe 1'"

//gnuplot -p -e "set title 'Courbe d apprentissage (Widrow-Hoff)'; set xlabel 'Epoque'; set ylabel 'Erreur quadratique totale'; set grid; plot 'erreurs.dat' using 1:2 with lines lw 2 title 'Erreur'"

    return 0;
}