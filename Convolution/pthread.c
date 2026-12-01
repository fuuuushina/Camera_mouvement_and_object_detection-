#include <stdio.h>
#include <pthread.h>


#define N 3
#define H 10

typedef struct {
    int numero;
    int y_debut;
    int y_fin;
} ArgsThread;

void *dire_bonjour(void *arg) {
    ArgsThread *thread_args = (ArgsThread *)arg;
    int num = thread_args->numero;
    //         ↑       ↑
    //         |       "arg pointe en réalité vers un ArgsThread"
    //         "va lire la valeur à cette adresse"
    printf("Thread %d : lignes %d a %d\n", thread_args->numero, thread_args->y_debut, thread_args->y_fin);
    return NULL;
}

int main(void) {
    
    ArgsThread args[N];
    pthread_t t[N];

    for(int i = 0; i < N; i++){
        args[i].numero = i;
        args[i].y_debut = i * (H / N);
        if (i == N - 1) {
            args[i].y_fin = H; // Le dernier thread prend le reste
        } else {
            args[i].y_fin = (i + 1) * (H / N);
        }
        pthread_create(&t[i], NULL, dire_bonjour, &args[i]);
        
    }

    printf("Bonjour depuis main !\n");

    for(int i = 0; i < N; i++){
        pthread_join(t[i], NULL); 
    }
    printf("Les threads ont fini.\n");
    return 0;
}