
/*
 * TD C - Convolution d'images et parallélisation (filtre de Sobel)
 * Compilation : gcc main.c -o main -Wall -O2 -pthread -lm
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ctype.h>
#include <math.h>
#include <time.h>
#include <pthread.h>

#define NB_REPET 10   // nombre d'essais pour calculer le temps moyen
#define CAM_W 160
#define CAM_H 120

// 1 : on prend une photo avec la caméra du Raspberry Pi et on la traite
// 0 : on traite directement glaciersecret.ppm

#define UTILISER_CAMERA 1


// Paramètres transmis à chaque thread
typedef struct {
    float (*kernel)[3];      // masque 3x3
    unsigned char *src;      // image source (lecture seule)
    float *dst;              // image résultat, partagée entre les threads
    int W, H;                // dimensions de l'image
    int y_debut, y_fin;      // bande traitée : lignes y_debut <= y < y_fin
} ArgsThread;





// Convolution 3x3 sur les lignes [y_debut, y_fin[ avec padding de zéros.
// Pour la version séquentielle on appelle avec y_debut = 0 et y_fin = H.
void convolution(float kernel[3][3], unsigned char *img,float *dist, int W, int H, int y_debut, int y_fin) {

    for (int y = y_debut; y < y_fin; y++){
        for (int x = 0; x < W; x++){
            float sum = 0.0f;
            for (int i = -1; i <= 1; i++){
                for (int j = -1; j <= 1; j++){
                    int xi = x + j;
                    int yi = y + i;
                    // si le pixel est hors de l'image on l'ignore (= padding de zéros)
                    if (xi >= 0 && xi < W && yi >= 0 && yi < H){
                        sum += kernel[i + 1][j + 1] * img[yi * W + xi];
                    }
                }
            }
            dist[y * W + x] = sum;
        }
    }



}


// Fonction exécutée par chaque thread : convolution sur sa bande
void *thread_convolution(void *arg) {

    ArgsThread *thread_args = (ArgsThread *)arg;

    convolution(thread_args->kernel, thread_args->src, thread_args->dst, thread_args->W, thread_args->H, thread_args->y_debut, thread_args->y_fin);
    return NULL;
}


// Convolution avec n threads : l'image est découpée en n bandes horizontales.
// Pas besoin de mutex : chaque thread écrit dans sa propre bande et img est seulement lue.
void convolution_mt(float kernel[3][3], unsigned char *img, float *dst,
                    int W, int H, int n) {
    ArgsThread args[n];   // une structure par thread pour que chacun garde ses paramètres
    pthread_t t[n];

    for(int i = 0; i < n; i++) {
        args[i].kernel = kernel;
        args[i].src = img;
        args[i].dst = dst;
        args[i].W = W;
        args[i].H = H;
        args[i].y_debut = i * (H / n);
        if (i == n - 1) {
            args[i].y_fin = H; // Le dernier thread prend le reste
        } else {
            args[i].y_fin = (i + 1) * (H / n);
        }
        pthread_create(&t[i], NULL, thread_convolution, &args[i]);
    }
    // on attend la fin de tous les threads avant d'utiliser le résultat
    for(int i = 0; i < n; i++) {
        pthread_join(t[i], NULL);
    }
}




// Module du gradient M = sqrt(Sh^2 + Sv^2), saturé à 255
void fusion(float *Sh, float *Sv, unsigned char *out, int W, int H){

    for (int i = 0; i < W * H; i++) {
        double m = sqrt((double)Sh[i] * Sh[i] + (double)Sv[i] * Sv[i]);
        if (m > 255.0) {

            out[i] = 255;}

        else {
            out[i] = (unsigned char)m;
        }
    }
}




// Lit un entier de l'en-tête en sautant les blancs et les commentaires (# ...)
int lire_entier(FILE *fp, int *v) {
    int c;
    while ((c = fgetc(fp)) != EOF) {
        if (c == '#') {                                   // commentaire : on saute jusqu'à la fin de ligne
            while ((c = fgetc(fp)) != EOF && c != '\n');
        } else if (!isspace(c)) {                         // début du nombre : on remet le caractère
            ungetc(c, fp);
            break;
        }
    }
    return fscanf(fp, "%d", v) == 1;

}


// Lecture d'une image PGM (P2) ou PPM (P3, P6), convertie en niveaux de gris
unsigned char *lire_image(const char *nom, int *W, int *H) {
    FILE *fp = fopen(nom, "rb");
    if (fp == NULL) { perror(nom); return NULL; }

    char magic[3];
    int maxval;
    if (fscanf(fp, "%2s", magic) != 1 ||
        !lire_entier(fp, W) || !lire_entier(fp, H) || !lire_entier(fp, &maxval)) {
        fprintf(stderr, "%s : en-tete invalide\n", nom);
        fclose(fp); return NULL;
    }


    unsigned char *gris = malloc(*W * *H);

    if (gris == NULL) { fclose(fp); return NULL; }

    if (magic[1] == '2') {                    // gris, pixels écrits en texte
        for (int i = 0; i < *W * *H; i++) {
            int v;

            if (fscanf(fp, "%d", &v) != 1) { free(gris); fclose(fp); return NULL; }
            gris[i] = v;
        }
    }
    else if (magic[1] == '6') {               // couleur, pixels en binaire

        fgetc(fp);                            // consomme le blanc après 255
        unsigned char *rgb = malloc(*W * *H * 3);
        if (rgb == NULL) { free(gris); fclose(fp); return NULL; }
        if (fread(rgb, 1, *W * *H * 3, fp) != (size_t)(*W * *H * 3)) {
            fprintf(stderr, "%s : fichier tronque\n", nom);
            free(rgb); free(gris); fclose(fp); return NULL;

        }
        // conversion en gris : Y = 0.299 R + 0.587 G + 0.114 B (+0.5 pour arrondir)
        for (int i = 0; i < *W * *H; i++)
            gris[i] = (unsigned char)(0.299f*rgb[3*i] + 0.587f*rgb[3*i+1] + 0.114f*rgb[3*i+2] + 0.5f);
        free(rgb);
    }
    else if (magic[1] == '3') {               // couleur, pixels écrits en texte
        for (int i = 0; i < *W * *H; i++) {
            int r, g, b;
            if (fscanf(fp, "%d %d %d", &r, &g, &b) != 3) {   // 3 valeurs par pixel
                free(gris); fclose(fp); return NULL;

            }
            gris[i] = (unsigned char)(0.299f * r + 0.587f * g + 0.114f * b + 0.5f);
        }
    }
    else {
        printf("Format %s non gere\n", magic);
        free(gris); fclose(fp); return NULL;
    }

    fclose(fp);
    return gris;
}


// Écriture d'une image en niveaux de gris au format PGM binaire (P5)
int ecrire_pgm(const char *nom, const unsigned char *img, int W, int H) {
    FILE *fp = fopen(nom, "wb");
    if (fp == NULL) { perror(nom); return -1; }
    fprintf(fp, "P5\n%d %d\n255\n", W, H);   // en-tête PGM binaire
    fwrite(img, 1, W * H, fp);               // les pixels, 1 octet chacun
    fclose(fp);
    return 0;
}



// Sauvegarde |Sh| ou |Sv| saturé à 255, pour visualiser chaque gradient
void sauver_gradient_abs(const char *nom, float *g, int W, int H) {
    unsigned char *tmp = malloc(W * H);

    if (tmp == NULL) return;
    for (int i = 0; i < W * H; i++) {
        float v = fabsf(g[i]);
        if (v > 255.0f) tmp[i] = 255;
        else            tmp[i] = (unsigned char)v;
    }
    ecrire_pgm(nom, tmp, W, H);
    free(tmp);
}


// Temps réel écoulé en ms. On n'utilise pas clock() car il additionne
// le temps CPU de tous les threads, ce qui cacherait le gain du multithread.
double maintenant_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}


// Capture une image webcam en gris 160x120 directement dans buf
int capturer_webcam(unsigned char *buf, int W, int H) {
    char cmd[512];
    snprintf(cmd, sizeof cmd,
             "ffmpeg -loglevel error -f v4l2 -i /dev/video0 "
             "-vf \"select=gte(n\\,15),scale=%d:%d\" -frames:v 1 "
             "-f rawvideo -pix_fmt gray -", W, H);

    FILE *p = popen(cmd, "r");
    if (p == NULL) return -1;
    size_t lus = fread(buf, 1, W * H, p);
    int ret = pclose(p);
    if (lus != (size_t)(W * H) || ret != 0) return -1;
    return 0;
}



int main(void) {
    int W, H;

/*#if UTILISER_CAMERA
    // Capture AVANT le traitement, puis conversion JPEG -> PPM (P6) avec ImageMagick
    // (installation : sudo apt install imagemagick)
    if (system("rpicam-still -o capture.jpg -t 1000 --width 640 --height 480") != 0 ||
        system("convert capture.jpg capture.ppm") != 0) {
        fprintf(stderr, "Échec de la capture\n");
        return 1;
    }
    printf("Image enregistrée dans capture.jpg\n");
    const char *base = "capture";
#else
    const char *base = "glaciersecret";
#endi

    char nom[256];
    snprintf(nom, sizeof nom, "%s.ppm", base);*/

    W = CAM_W;
    H = CAM_H;
    unsigned char *img = malloc(W * H);
    if (img == NULL) return 1;
    if (capturer_webcam(img, W, H) != 0) {
        fprintf(stderr, "Echec capture webcam\n");
        free(img);
    return 1;
}
ecrire_pgm("capture.pgm", img, W, H);   // la photo d'origine, pour comparer
    char nom[256];
    const char *base = "capture";

    float SH[3][3] = { {-1, 0, 1}, {-2, 0, 2}, {-1, 0, 1} };
    float SV[3][3] = { {-1, -2, -1}, {0, 0, 0}, {1, 2, 1} };

    float *sh = malloc(W * H * sizeof(float));       // gradient horizontal
    float *sv = malloc(W * H * sizeof(float));       // gradient vertical
    float *sh_ref = malloc(W * H * sizeof(float));   // gradient horizontal (référence séquentielle)
    float *sv_ref = malloc(W * H * sizeof(float));   // gradient vertical (référence séquentielle)
    unsigned char *out = malloc(W * H);              // image finale M

    if (sh == NULL || sv == NULL || sh_ref == NULL || sv_ref == NULL || out == NULL) {
        fprintf(stderr, "Erreur d'allocation\n");

        free(sh); free(sv); free(sh_ref); free(sv_ref); free(out); free(img);
        return 1;
    }


    // Mesure du temps moyen (hors lecture/écriture des fichiers) pour n = 1, 2, 4 et 8.
    // On teste directement les 4 valeurs demandées pour remplir le tableau.
    int n_threads[] = {1, 2, 4, 8};

    for (int i = 0; i < 4; i++) {
        int n = n_threads[i];

        double total = 0.0;

        for (int r = 0; r < NB_REPET; r++) {
            double t0 = maintenant_ms();
            convolution_mt(SH, img, sh, W, H, n);
            convolution_mt(SV, img, sv, W, H, n);
            total += maintenant_ms() - t0;
        }
        printf("n = %d : %.3f ms\n", n, total / NB_REPET);
    }



    // Version séquentielle : sert de reference pour verifier le résultat
    double start_time_ref = maintenant_ms();
    convolution(SH, img, sh_ref, W, H, 0, H);
    convolution(SV, img, sv_ref, W, H, 0, H);
    double end_time_ref = maintenant_ms();
    fusion(sh_ref, sv_ref, out, W, H);



    printf("Temps de référence séquentiel: %.2f ms\n", end_time_ref - start_time_ref);

    snprintf(nom, sizeof nom, "%s_H.pgm", base);
    sauver_gradient_abs(nom, sh, W, H);
    snprintf(nom, sizeof nom, "%s_V.pgm", base);

    sauver_gradient_abs(nom, sv, W, H);

    // Vérification : le résultat multithread doit être identique au séquentiel
    if (memcmp(sh, sh_ref, W * H * sizeof(float)) == 0 &&
        memcmp(sv, sv_ref, W * H * sizeof(float)) == 0) {
        printf("Resultat identique a la version sequentielle\n");
    } else {
        printf("ATTENTION : resultat different !\n");


    }

    snprintf(nom, sizeof nom, "%s_sobel.pgm", base);

    ecrire_pgm(nom, out, W, H);

    free(sh); free(sv); free(sh_ref); free(sv_ref); free(out); free(img);
    return 0;




}