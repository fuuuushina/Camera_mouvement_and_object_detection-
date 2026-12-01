#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <math.h>
#include <sys/stat.h>

#include "load_mnist.h"

#define N_IN 784
#ifndef N_HID
#define N_HID 100
#endif
#define N_OUT 10
#define N_TRAIN 60000
#define N_TEST 10000

static const char bigl[96] =
"@MBHENR#KWXDFPQASUZbdehx*8Gm&04LOVYkpq5Tagns69owz$CIu23Jcfry%1v7l+it[]{}?j|()=~!-/<>^^^_';,:`. ";


void print_image(image *img)
{
    for (int i = 0; i < __SIZE_IMAGE * __SIZE_IMAGE; i++) {
        printf("%c ", bigl[(int)(img->imgbuf[i] / 2.7)]);
        if ((i + 1) % __SIZE_IMAGE == 0)
            printf("\n");
    }
    printf("label : %d\n", img->label);
}

float random_init(float min, float max)
{
    return ((float)rand() / RAND_MAX) * (max - min) + min;
}

float sigmoide(float x)
{
    return 1.0f / (1.0f + expf(-x));
}

// poids entre -1/sqrt(n) et 1/sqrt(n) pour ne pas saturer la sigmoide
void init_poids(int lignes, int cols, float W[lignes][cols])
{
    float r = 1.0f / sqrtf(cols);
    for (int i = 0; i < lignes; i++)
        for (int j = 0; j < cols; j++)
            W[i][j] = random_init(-r, r);
}

void normaliser_image(image *img, float X[N_IN])
{
    for (int i = 0; i < N_IN; i++)
        X[i] = img->imgbuf[i] / 255.0f;
}

int argmax(float *v, int n)
{
    int max = 0;
    for (int i = 1; i < n; i++)
        if (v[i] > v[max])
            max = i;
    return max;
}

void couche_avant(int n_in, int n_out, float entree[n_in], float W[n_out][n_in], float sortie[n_out])
{
    for (int i = 0; i < n_out; i++) {
        float pot = 0;
        for (int j = 0; j < n_in; j++)
            pot += W[i][j] * entree[j];
        sortie[i] = sigmoide(pot);
    }
}

void propagation(float X[N_IN], float W1[N_HID][N_IN], float W2[N_OUT][N_HID], float H[N_HID], float Y[N_OUT])
{
    couche_avant(N_IN, N_HID, X, W1, H);
    couche_avant(N_HID, N_OUT, H, W2, Y);
}

void delta_sortie(float Y[N_OUT], int label, float d_out[N_OUT])
{
    for (int i = 0; i < N_OUT; i++) {
        float Yd = 0;
        if (i == label)
            Yd = 1;
        d_out[i] = Y[i] * (1 - Y[i]) * (Yd - Y[i]);
    }
}

void delta_cachee(float H[N_HID], float W2[N_OUT][N_HID], float d_out[N_OUT], float d_hid[N_HID])
{
    for (int h = 0; h < N_HID; h++) {
        float somme = 0;
        for (int i = 0; i < N_OUT; i++)
            somme += d_out[i] * W2[i][h];
        d_hid[h] = H[h] * (1 - H[h]) * somme;
    }
}

void maj_poids(int n_in, int n_out, float W[n_out][n_in], float delta[n_out], float entree[n_in], float epsilon)
{
    for (int i = 0; i < n_out; i++)
        for (int j = 0; j < n_in; j++)
            W[i][j] += epsilon * delta[i] * entree[j];
}

void apprendre(image *img, float W1[N_HID][N_IN], float W2[N_OUT][N_HID], float epsilon)
{
    float X[N_IN], H[N_HID], Y[N_OUT];
    float d_out[N_OUT], d_hid[N_HID];

    normaliser_image(img, X);
    propagation(X, W1, W2, H, Y);

    delta_sortie(Y, img->label, d_out);
    delta_cachee(H, W2, d_out, d_hid);   // il faut le faire avant de modifier W2

    maj_poids(N_HID, N_OUT, W2, d_out, H, epsilon);
    maj_poids(N_IN, N_HID, W1, d_hid, X, epsilon);
}

// erreur de l'etape 8 sur p images d'entrainement + taux de bonnes reponses
float calcul_err(int p, float W1[N_HID][N_IN], float W2[N_OUT][N_HID], float *taux)
{
    float X[N_IN], H[N_HID], Y[N_OUT], d_out[N_OUT];
    image img;
    float err = 0;
    int bons = 0;

    for (int k = 0; k < p; k++) {
        read_training_image(rand() % N_TRAIN, &img);
        normaliser_image(&img, X);
        propagation(X, W1, W2, H, Y);

        delta_sortie(Y, img.label, d_out);
        for (int i = 0; i < N_OUT; i++)
            err += fabsf(d_out[i]);

        if (argmax(Y, N_OUT) == img.label)
            bons++;
    }
    *taux = 100.0f * bons / p;
    return err / p;
}

// test sur les 10000 images, confusion[reel][predit]
float tester(float W1[N_HID][N_IN], float W2[N_OUT][N_HID], int confusion[N_OUT][N_OUT])
{
    float X[N_IN], H[N_HID], Y[N_OUT];
    image img;
    int bons = 0;

    for (int a = 0; a < N_OUT; a++)
        for (int b = 0; b < N_OUT; b++)
            confusion[a][b] = 0;

    for (int k = 0; k < N_TEST; k++) {
        read_test_image(k, &img);
        normaliser_image(&img, X);
        propagation(X, W1, W2, H, Y);

        int pred = argmax(Y, N_OUT);
        confusion[img.label][pred]++;
        if (pred == img.label)
            bons++;
    }
    return 100.0f * bons / N_TEST;
}


// ./main [epsilon] [seuil]
int main(int argc, char *argv[])
{
    static float W1[N_HID][N_IN];
    static float W2[N_OUT][N_HID];
    int confusion[N_OUT][N_OUT];

    float epsilon = 0.1;
    float seuil = 0.015;
    int p = 1000;
    long it_max = 2000000;

    if (argc > 1)
        epsilon = atof(argv[1]);
    if (argc > 2)
        seuil = atof(argv[2]);
    printf("epsilon = %g, seuil = %g, N_HID = %d\n", epsilon, seuil, N_HID);

    unsigned int graine = time(NULL);
    srand(graine);
    init_poids(N_HID, N_IN, W1);
    init_poids(N_OUT, N_HID, W2);

    // apprentissage
    open_training_files();

    image img;
    read_training_image(rand() % N_TRAIN, &img);
    print_image(&img);

    FILE *f_courbe = fopen("courbe_apprentissage.csv", "w");
    fprintf(f_courbe, "iteration,err,taux_train\n");

    // copie de la courbe dans courbes/ pour garder tous les lancements
    char nom[128];
    mkdir("courbes", 0755);
    sprintf(nom, "courbes/eps%g_seuil%g_hid%d_%u.csv", epsilon, seuil, N_HID, graine);
    FILE *f_copie = fopen(nom, "w");
    fprintf(f_copie, "iteration,err,taux_train\n");

    long it = 0;
    float err = 1;
    float taux = 0;
    long it_90 = -1, it_95 = -1;
    clock_t debut = clock();

    while (err > seuil && it < it_max) {
        read_training_image(rand() % N_TRAIN, &img);
        apprendre(&img, W1, W2, epsilon);
        it++;

        if (it % 1000 == 0) {
            err = calcul_err(p, W1, W2, &taux);
            fprintf(f_courbe, "%ld,%f,%f\n", it, err, taux);
            fprintf(f_copie, "%ld,%f,%f\n", it, err, taux);

            if (it_90 == -1 && taux >= 90)
                it_90 = it;
            if (it_95 == -1 && taux >= 95)
                it_95 = it;
            if (it % 10000 == 0)
                printf("it %ld : Err = %f, %.1f %% de bonnes reponses\n", it, err, taux);
        }
    }

    double duree = (double)(clock() - debut) / CLOCKS_PER_SEC;
    fclose(f_courbe);
    fclose(f_copie);
    close_training_files();

    printf("\nFin apres %ld iterations (Err = %f, %.1f %%, %.1f s)\n", it, err, taux, duree);

    // test
    open_test_files();
    float taux_test = tester(W1, W2, confusion);
    close_test_files();

    printf("Base de test : %.2f %% de bonnes reponses\n", taux_test);

    FILE *f_conf = fopen("confusion.csv", "w");
    fprintf(f_conf, "reel\\predit");
    for (int b = 0; b < N_OUT; b++)
        fprintf(f_conf, ",%d", b);
    fprintf(f_conf, "\n");
    for (int a = 0; a < N_OUT; a++) {
        fprintf(f_conf, "%d", a);
        for (int b = 0; b < N_OUT; b++)
            fprintf(f_conf, ",%d", confusion[a][b]);
        fprintf(f_conf, "\n");
    }
    fclose(f_conf);

    // resume a l'ecran et dans resume.txt
    FILE *f_res = fopen("resume.txt", "w");
    FILE *sorties[2] = {stdout, f_res};

    for (int f = 0; f < 2; f++) {
        FILE *out = sorties[f];
        fprintf(out, "\nIterations pour 90 %% : %ld\n", it_90);
        fprintf(out, "Iterations pour 95 %% : %ld\n", it_95);
        fprintf(out, "Iterations totales : %ld\n", it);
        fprintf(out, "Err finale : %f\n", err);
        fprintf(out, "Taux entrainement : %.1f %%\n", taux);
        fprintf(out, "Temps : %.1f s\n", duree);
        fprintf(out, "Taux test : %.2f %%\n\n", taux_test);

        fprintf(out, "Chiffre | Images | Bonnes | Taux | Confusion la plus frequente\n");
        for (int a = 0; a < N_OUT; a++) {
            int total = 0;
            int pire = (a == 0) ? 1 : 0;
            for (int b = 0; b < N_OUT; b++) {
                total += confusion[a][b];
                if (b != a && confusion[a][b] > confusion[a][pire])
                    pire = b;
            }
            fprintf(out, "%d | %d | %d | %.2f %% | %d (%d fois)\n",
                    a, total, confusion[a][a], 100.0f * confusion[a][a] / total, pire, confusion[a][pire]);
        }
    }
    fclose(f_res);

    // une ligne par lancement dans historique.csv
    FILE *test = fopen("historique.csv", "r");
    int nouveau = (test == NULL);
    if (test != NULL)
        fclose(test);

    FILE *f_hist = fopen("historique.csv", "a");
    if (nouveau)
        fprintf(f_hist, "date,graine,N_HID,epsilon,seuil,p,iterations,it_90,it_95,err_final,taux_train,taux_test,temps_s\n");

    char date[20];
    time_t t = time(NULL);
    strftime(date, 20, "%Y-%m-%d %H:%M", localtime(&t));

    fprintf(f_hist, "%s,%u,%d,%g,%g,%d,%ld,%ld,%ld,%f,%.1f,%.2f,%.1f\n",
            date, graine, N_HID, epsilon, seuil, p, it, it_90, it_95, err, taux, taux_test, duree);
    fclose(f_hist);

    return 0;
}