/*
 * TD C - Convolution d'images et parallelisation : filtre de Sobel
 *
 * Compilation : gcc main.c -o main -Wall -O2 -pthread -lm
 *
 * Utilisation :
 *   ./main lena.pgm            -> mesure n = 1, 2, 4, 8 et affiche le tableau
 *   ./main lena.pgm 4          -> mesure seulement n = 4
 *   ./main glaciersecret.ppm   -> idem pour l'autre image
 *
 * Images produites (hors mesure) :
 *   <nom>_sobel.pgm : module du gradient M = sqrt(Sh^2 + Sv^2), sature a 255
 *   <nom>_H.pgm     : |Sh| (contours verticaux)
 *   <nom>_V.pgm     : |Sv| (contours horizontaux)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <time.h>
#include <pthread.h>

#define NB_REPET 20     /* nombre de mesures pour calculer la moyenne */


/* ------------------------------------------------------------------ */
/*  Parametres transmis a chaque thread                               */
/* ------------------------------------------------------------------ */
typedef struct {
    float (*kernel)[3];          /* masque 3x3                         */
    const unsigned char *src;    /* image source (lecture seule)       */
    float *dst;                  /* image resultat (partagee)          */
    int W, H;                    /* dimensions de l'image              */
    int y_debut, y_fin;          /* bande traitee : lignes [debut,fin[ */
} ArgsThread;


/* ------------------------------------------------------------------ */
/*  Convolution 3x3 avec padding de zeros, sur les lignes             */
/*  y_debut <= y < y_fin. La version sequentielle correspond a        */
/*  l'appel avec y_debut = 0 et y_fin = H.                            */
/* ------------------------------------------------------------------ */
void convolution(float kernel[3][3], const unsigned char *img, float *dst,
                 int W, int H, int y_debut, int y_fin) {
    for (int y = y_debut; y < y_fin; y++) {
        for (int x = 0; x < W; x++) {
            float sum = 0.0f;
            for (int i = -1; i <= 1; i++) {
                for (int j = -1; j <= 1; j++) {
                    int xi = x + j;
                    int yi = y + i;
                    /* Test sur H (et non y_fin) : un thread peut lire
                       les lignes voisines de sa bande dans img.       */
                    if (xi >= 0 && xi < W && yi >= 0 && yi < H)
                        sum += kernel[i + 1][j + 1] * img[yi * W + xi];
                    /* sinon : pixel hors image = 0 (padding)          */
                }
            }
            dst[y * W + x] = sum;
        }
    }
}


/* Fonction executee par chaque thread : convolution sur sa bande */
void *thread_convolution(void *arg) {
    ArgsThread *a = (ArgsThread *)arg;
    convolution(a->kernel, a->src, a->dst, a->W, a->H, a->y_debut, a->y_fin);
    return NULL;
}


/* ------------------------------------------------------------------ */
/*  Convolution multithread : l'image est decoupee en n bandes        */
/*  horizontales d'environ H/n lignes, le dernier thread prend le     */
/*  reste. Aucun mutex : chaque thread ecrit uniquement dans ses      */
/*  lignes de dst (bandes disjointes) et img n'est que lue.           */
/* ------------------------------------------------------------------ */
void convolution_mt(float kernel[3][3], const unsigned char *img, float *dst,
                    int W, int H, int n) {
    ArgsThread args[n];          /* une structure PAR thread */
    pthread_t t[n];
    int hauteur_bande = H / n;

    for (int i = 0; i < n; i++) {
        args[i].kernel  = kernel;
        args[i].src     = img;
        args[i].dst     = dst;
        args[i].W       = W;
        args[i].H       = H;
        args[i].y_debut = i * hauteur_bande;
        if (i == n - 1)
            args[i].y_fin = H;                    /* le dernier prend le reste */
        else
            args[i].y_fin = (i + 1) * hauteur_bande;
        pthread_create(&t[i], NULL, thread_convolution, &args[i]);
    }
    for (int i = 0; i < n; i++)
        pthread_join(t[i], NULL);                 /* attendre tous les threads */
}


/* ------------------------------------------------------------------ */
/*  Module du gradient M = sqrt(Sh^2 + Sv^2), sature a 255            */
/* ------------------------------------------------------------------ */
void fusion(const float *Sh, const float *Sv, unsigned char *out, int W, int H) {
    for (int i = 0; i < W * H; i++) {
        double m = sqrt((double)Sh[i] * Sh[i] + (double)Sv[i] * Sv[i]);
        if (m > 255.0)
            out[i] = 255;
        else
            out[i] = (unsigned char)m;
    }
}


/* ------------------------------------------------------------------ */
/*  Lecture d'images PGM (P2, P5) et PPM (P6)                         */
/*  Les images couleur sont converties en niveaux de gris :           */
/*  Y = 0.299 R + 0.587 G + 0.114 B                                   */
/* ------------------------------------------------------------------ */

/* Lit un entier de l'en-tete en sautant les blancs et les commentaires # */
static int lire_entier_entete(FILE *fp, int *v) {
    int c;
    while ((c = fgetc(fp)) != EOF) {
        if (c == '#') {
            while ((c = fgetc(fp)) != '\n' && c != EOF)
                ;
        } else if (!isspace(c)) {
            ungetc(c, fp);
            break;
        }
    }
    return fscanf(fp, "%d", v) == 1;
}

unsigned char *lire_image(const char *nom, int *W, int *H) {
    FILE *fp = fopen(nom, "rb");
    if (fp == NULL) { perror(nom); return NULL; }

    char magic[3];
    int maxval;
    if (fscanf(fp, "%2s", magic) != 1 ||
        !lire_entier_entete(fp, W) || !lire_entier_entete(fp, H) ||
        !lire_entier_entete(fp, &maxval) || *W <= 0 || *H <= 0) {
        fprintf(stderr, "%s : en-tete invalide\n", nom);
        fclose(fp);
        return NULL;
    }

    int nb = *W * *H;
    unsigned char *gris = malloc(nb);
    if (gris == NULL) { fclose(fp); return NULL; }

    if (magic[0] == 'P' && magic[1] == '2') {         /* gris, texte   */
        for (int i = 0; i < nb; i++) {
            int v;
            if (fscanf(fp, "%d", &v) != 1) {
                fprintf(stderr, "%s : fichier incomplet\n", nom);
                free(gris); fclose(fp); return NULL;
            }
            gris[i] = (unsigned char)v;
        }
    }
    else if (magic[0] == 'P' && magic[1] == '5') {    /* gris, binaire */
        fgetc(fp);                                    /* blanc apres maxval */
        if (fread(gris, 1, nb, fp) != (size_t)nb) {
            fprintf(stderr, "%s : fichier incomplet\n", nom);
            free(gris); fclose(fp); return NULL;
        }
    }
    else if (magic[0] == 'P' && magic[1] == '6') {    /* couleur, binaire */
        fgetc(fp);                                    /* blanc apres maxval */
        unsigned char *rgb = malloc((size_t)nb * 3);
        if (rgb == NULL || fread(rgb, 1, (size_t)nb * 3, fp) != (size_t)nb * 3) {
            fprintf(stderr, "%s : fichier incomplet\n", nom);
            free(rgb); free(gris); fclose(fp); return NULL;
        }
        for (int i = 0; i < nb; i++)
            gris[i] = (unsigned char)(0.299f * rgb[3 * i] + 0.587f * rgb[3 * i + 1]
                                      + 0.114f * rgb[3 * i + 2] + 0.5f);
        free(rgb);
    }
    else {
        fprintf(stderr, "%s : format %s non gere\n", nom, magic);
        free(gris); fclose(fp); return NULL;
    }

    fclose(fp);
    return gris;
}


/* Ecriture d'une image en niveaux de gris au format PGM binaire (P5) */
int ecrire_pgm(const char *nom, const unsigned char *img, int W, int H) {
    FILE *fp = fopen(nom, "wb");
    if (fp == NULL) { perror(nom); return -1; }
    fprintf(fp, "P5\n%d %d\n255\n", W, H);
    fwrite(img, 1, (size_t)W * H, fp);
    fclose(fp);
    return 0;
}


/* Sauvegarde |g| saturee a 255 (pour visualiser Sh ou Sv seuls) */
void sauver_gradient_abs(const char *nom, const float *g, int W, int H) {
    unsigned char *tmp = malloc((size_t)W * H);
    if (tmp == NULL) return;
    for (int i = 0; i < W * H; i++) {
        float v = fabsf(g[i]);
        tmp[i] = (v > 255.0f) ? 255 : (unsigned char)v;
    }
    ecrire_pgm(nom, tmp, W, H);
    free(tmp);
}


/* ------------------------------------------------------------------ */
/*  Mesure du temps                                                   */
/* ------------------------------------------------------------------ */

/* Temps reel ecoule en ms. On n'utilise pas clock() : il mesure le
   temps CPU cumule de tous les threads, ce qui masquerait le gain.  */
double maintenant_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

/* Calcule Sh et Sv : version sequentielle si n == 0, sinon n threads */
void calculer_gradients(float SH[3][3], float SV[3][3], const unsigned char *img,
                        float *sh, float *sv, int W, int H, int n) {
    if (n == 0) {
        convolution(SH, img, sh, W, H, 0, H);
        convolution(SV, img, sv, W, H, 0, H);
    } else {
        convolution_mt(SH, img, sh, W, H, n);
        convolution_mt(SV, img, sv, W, H, n);
    }
}

/* Temps moyen (ms) des deux convolutions sur NB_REPET essais.
   Lecture/ecriture des fichiers et fusion sont hors mesure.        */
double mesurer(float SH[3][3], float SV[3][3], const unsigned char *img,
               float *sh, float *sv, int W, int H, int n) {
    /* Essai d'echauffement non compte : met les donnees en cache */
    calculer_gradients(SH, SV, img, sh, sv, W, H, n);

    double total = 0.0;
    for (int r = 0; r < NB_REPET; r++) {
        double t0 = maintenant_ms();
        calculer_gradients(SH, SV, img, sh, sv, W, H, n);
        total += maintenant_ms() - t0;
    }
    return total / NB_REPET;
}


/* Construit "<nom sans dossier ni extension><suffixe>" */
void nom_sortie(char *res, size_t taille, const char *entree, const char *suffixe) {
    const char *base = strrchr(entree, '/');
    base = (base != NULL) ? base + 1 : entree;
    const char *point = strrchr(base, '.');
    int longueur = (point != NULL) ? (int)(point - base) : (int)strlen(base);
    snprintf(res, taille, "%.*s%s", longueur, base, suffixe);
}


/* ------------------------------------------------------------------ */
int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage : %s <image.pgm|image.ppm> [n_threads]\n", argv[0]);
        return 1;
    }
    const char *fichier = argv[1];

    /* n passe en argument : on ne mesure que ce n. Sinon : 1, 2, 4, 8 */
    int liste[] = {1, 2, 4, 8};
    int n_choisi = 0;
    int *ns = liste;
    int nb_n = 4;
    if (argc >= 3) {
        n_choisi = atoi(argv[2]);
        if (n_choisi < 1) {
            fprintf(stderr, "Le nombre de threads doit etre >= 1\n");
            return 1;
        }
        ns = &n_choisi;
        nb_n = 1;
    }

    int W, H;
    unsigned char *img = lire_image(fichier, &W, &H);
    if (img == NULL) return 1;

    /* Masques de Sobel */
    float SH[3][3] = { {-1, 0, 1}, {-2, 0, 2}, {-1, 0, 1} };    /* gradient horizontal */
    float SV[3][3] = { {-1, -2, -1}, {0, 0, 0}, {1, 2, 1} };    /* gradient vertical   */

    size_t taille = (size_t)W * H;
    float *sh     = malloc(taille * sizeof(float));   /* resultats multithread  */
    float *sv     = malloc(taille * sizeof(float));
    float *sh_ref = malloc(taille * sizeof(float));   /* reference sequentielle */
    float *sv_ref = malloc(taille * sizeof(float));
    unsigned char *out = malloc(taille);              /* image finale M         */
    if (!sh || !sv || !sh_ref || !sv_ref || !out) {
        fprintf(stderr, "Erreur d'allocation\n");
        return 1;
    }

    printf("Image %s : %d x %d, moyenne sur %d essais\n\n", fichier, W, H, NB_REPET);

    /* Reference sequentielle : sert a verifier le resultat (question 6) */
    double t_seq = mesurer(SH, SV, img, sh_ref, sv_ref, W, H, 0);
    printf("Version sequentielle : %.3f ms\n\n", t_seq);

    /* T(1) : si n = 1 n'est pas dans la liste, on le mesure a part */
    double t1 = 0.0;
    if (ns[0] != 1)
        t1 = mesurer(SH, SV, img, sh, sv, W, H, 1);

    printf("| n threads | Temps (ms) | Acceleration T(1)/T(n) | Identique au sequentiel |\n");
    printf("|-----------|------------|------------------------|-------------------------|\n");
    for (int k = 0; k < nb_n; k++) {
        int n = ns[k];
        double t = mesurer(SH, SV, img, sh, sv, W, H, n);
        if (n == 1) t1 = t;

        int identique = memcmp(sh, sh_ref, taille * sizeof(float)) == 0
                     && memcmp(sv, sv_ref, taille * sizeof(float)) == 0;

        printf("| %9d | %10.3f | %22.2f | %-23s |\n",
               n, t, t1 / t, identique ? "oui" : "NON");
    }

    /* Images resultats (hors mesure) */
    char nom[512];
    fusion(sh, sv, out, W, H);
    nom_sortie(nom, sizeof nom, fichier, "_sobel.pgm");
    ecrire_pgm(nom, out, W, H);
    nom_sortie(nom, sizeof nom, fichier, "_H.pgm");
    sauver_gradient_abs(nom, sh, W, H);
    nom_sortie(nom, sizeof nom, fichier, "_V.pgm");
    sauver_gradient_abs(nom, sv, W, H);
    nom_sortie(nom, sizeof nom, fichier, "_*.pgm");
    printf("\nImages ecrites : %s\n", nom);

    free(sh); free(sv); free(sh_ref); free(sv_ref); free(out); free(img);
    return 0;
}