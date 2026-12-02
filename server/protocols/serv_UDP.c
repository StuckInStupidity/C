/* Serveur en mode UDP */
/* A Compiler par: gcc serv_UDP.c -o serv_UDP */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <errno.h>
#include <unistd.h>

int main(void) {
  int descript;
  ssize_t nb_car;
  struct sockaddr_in Adr_sock ;
  struct sockaddr_in Adr_client;
  char mess_recu[100], mess_emis[40] = " Koukou, signe serveur UDP";
  socklen_t long_adr = sizeof(Adr_sock);

  /* Creation de la socket */
  if ((descript = socket(AF_INET, SOCK_DGRAM, 0)) == -1) {
    perror("Serveur : probleme creation socket");
    exit(EXIT_FAILURE);
  }

  /* On intialise la structure d'adresse Internet avec les infos connues*/
  memset(&Adr_sock, 0, sizeof(Adr_sock));
  Adr_sock.sin_family = AF_INET;                        /* domaine */
  Adr_sock.sin_addr.s_addr = htonl(INADDR_ANY);         /* adr IP de la machine locale */
  Adr_sock.sin_port = htons (0);        /* le n° de port sera attribue' par le systeme */

  /* On associe au service un port local */
  if (bind(descript, (struct sockaddr *) &Adr_sock, sizeof(struct sockaddr_in) ) == -1) {
    perror("Serveur : probleme sur bind");
    close(descript);
    exit(EXIT_FAILURE);
  }

  /* Recuperation du n° port local qui est celui du serveur UDP*/
  long_adr = sizeof(Adr_sock);
  getsockname(descript, (struct sockaddr *) &Adr_sock, &long_adr);
  fprintf(stdout, " Serveur: n° port alloue' = %d\n", ntohs(Adr_sock.sin_port));

  /* Reception d'un message du client
     (buffer de 100 octets, comme le message envoye par le client,
     pour ne pas tronquer le datagramme) */
  long_adr = sizeof(Adr_client);
  nb_car = recvfrom(descript, mess_recu, sizeof(mess_recu) - 1, 0, (struct sockaddr *) &Adr_client, &long_adr);
  if (nb_car == -1) {
    perror("Serveur : erreur sur recvfrom");
    close(descript);
    exit(EXIT_FAILURE);
  }
  mess_recu[nb_car] = '\0';
  fprintf(stdout, "Serveur: j'ai recu %zd car correspondant a la chaine '%s'\n", nb_car, mess_recu);

  /* Envoi d'un message */
  nb_car = sendto(descript, mess_emis, sizeof(mess_emis), 0, (struct sockaddr *) &Adr_client, long_adr);
  if (nb_car == -1) {
    perror("Serveur : erreur sur sendto");
    close(descript);
    exit(EXIT_FAILURE);
  }
  fprintf(stdout, "Serveur: j'ai emis %zd car correspondant a la chaine '%s'\n", nb_car, mess_emis);

  /* Fermeture de la socket */
  close(descript);
  return 0;
}
