#include <stdlib.h>
#include <stdio.h>
#include <string.h>

//lit les valeurs du fichier et met à jour la rétine :  X
//mets a jour la valeur de la sortie désirée : Yd 
void lire_retine(char *tab,int classe,int *Yd){
char buff;
int i;
FILE *fd;
char nomfich[256];

sprintf(nomfich,"%d.txt",classe);
if((classe !=1)&&(classe !=0)){
	fprintf(stderr,"erreur mauvaise classe demandée\n");
	exit(1); }

fd = fopen(nomfich,"r");

i=0;
while(fscanf(fd,"%c",&buff) !=EOF){
	if((buff=='.') || (buff=='*')) {tab[i]=buff;i++;}
	if(buff=='0') *Yd=0;
	if(buff=='1') *Yd=1;
	}
fclose(fd);
}


// affiche le motif tab
void affiche(char *tab){
int i;

for (i=0;i<48;i++){
	if (i%6 == 0) printf("\n");
	if(tab[i]==0) printf(" ");
	else printf("%c",tab[i]);
	}
	printf("\n");
}


// sauve le motif bruité tab dans le fichier intitulé "[Yd]_[noise_level]_percent_noise_nb[file_number].np" 
void save(char* tab,int noise_level,int file_number,int Yd){
char name[30];
FILE* fd;
int i;
sprintf(name, "%d_%d_percent_noise_nb%d.np", Yd, noise_level,file_number);
printf("%s\n",name);
fd=fopen(name,"w");
for (i=0;i<48;i++){
if (i%6 ==0) fprintf(fd,"\n");
fprintf(fd,"%c",tab[i]);
}
fprintf(fd,"\n%d\n",Yd);
fclose(fd);
}

// duplique un motif (tableau de char)
void duplicate(char* source,char*dest){
int i;
for (i=0;i<48;i++)	dest[i]=source[i];
}

// genere le motif bruité buff
// noise_level est le niveau de bruit
// file number est le numero de fichier généré
// Yd est la classe du motif (0 ou 1)

void generate_noisy_pattern(char*buff,int noise_level, int file_number,int Yd){
int i,index_to_flip; 
int nb_pixels_to_flip = 48*noise_level/100;		//nombre total de pixel a inverser dans l'image
int memory_flipped[48]; 				//mémoire des pixels qui ont été inversés


printf("noise_level : %i ,  nb pixels to flip : %i \n",noise_level,nb_pixels_to_flip);

//initalisation du tableau des tirages deja efectués
for (i=0; i<48;i++) memory_flipped[i]=0;

index_to_flip=rand()%48;				//on tier au hasard un pixel à inverser

for (i=0; i<nb_pixels_to_flip;i++){			//pour chaque pixel à inverser : 
	while (memory_flipped[index_to_flip]==1)index_to_flip = rand()%48; //choisir l'indice d'un nouveau pixel qui n'a pas déja été inversé
	memory_flipped[index_to_flip]=1;

	if (buff[index_to_flip]=='.') buff[index_to_flip]='*';
	else buff[index_to_flip]='.';
}
save(buff,noise_level,file_number,Yd);


}





int main(){
int i,j;
char buff[48];
char noisy0[48];
char noisy1[48];
int Yd0=-1;
int Yd1=-1;

lire_retine(noisy0,0,&Yd0);     	//lecture de du motif de référence
lire_retine(noisy1,1,&Yd1);     	//lecture de du motif de référence

for (i=1;i<50;i+=2){		// génération des motifs bruités de 1% à 49% de bruit total dans l'image par pas de 2% 
	for (j=0;j<50;j++) {
		duplicate(noisy0,buff);
		generate_noisy_pattern(buff,i,j,Yd0);

		duplicate(noisy1,buff);
		generate_noisy_pattern(buff,i,j,Yd1);

	}	
}
return 0;
}
