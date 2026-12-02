/* Client en mode UDP */
/* A Compiler par: gcc cli_UDP.c -o cli_UDP */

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
  int descript;         /* Descripteur de la socket */
  int port;             /* N° port du serveur auquel on va se connecter */

  struct addrinfo hints, *res;  /* remplie par getaddrinfo (remplace gethostbyname, obsolete) */

  /* Structure contenant les infos sur la socket (adresse machine + n° port) */
  struct sockaddr_in Adr_locale;
  socklen_t long_adr = sizeof(Adr_locale);

  /* Structure adresse du serveur */
  struct sockaddr_in Adr_serveur;

  ssize_t nb_car;
  char mess_emis[100] = "Azul, signe client UDP";
  char mess_recu[100];
  char machine_serveur[100];

  /* Obtention du nom du serveur */
  fprintf(stdout,"Entrez le nom de la machine serveur : ");
  if (fscanf(stdin,"%99s", machine_serveur) != 1) {
    fprintf(stderr,"Erreur client : nom de serveur invalide\n");
    exit(EXIT_FAILURE);
  }

  /* Recuperer l'adresse IP du serveur */
  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_DGRAM;
  if (getaddrinfo(machine_serveur, NULL, &hints, &res) != 0) {
    fprintf(stderr,"Erreur client : echec getaddrinfo sur %s\n",
    machine_serveur);
    exit(EXIT_FAILURE);
  }

  /* Obtention du n° de port sur le serveur */
  fprintf(stdout,"Quel est le port du serveur : ");
  if (fscanf(stdin,"%d",&port) != 1) {
    fprintf(stderr,"Erreur client : numero de port invalide\n");
    freeaddrinfo(res);
    exit(EXIT_FAILURE);
  }

  /* Creation de la socket */
  if ((descript = socket (AF_INET, SOCK_DGRAM, 0)) == -1) {
    perror ("Client : probleme creation socket");
    freeaddrinfo(res);
    exit(EXIT_FAILURE);
  }

  /* Initialisation structure d'adresse Internet du client */
  memset(&Adr_locale, 0, sizeof(Adr_locale));
  Adr_locale.sin_family = AF_INET;                      /* domaine */
  Adr_locale.sin_addr.s_addr = htonl (INADDR_ANY);      /* adr IP de la machine locale */
  Adr_locale.sin_port = htons (0);          /* le n° de port est attribue' par le systeme */

  /* On associe au service un port local */
  if (bind(descript, (struct sockaddr *) &Adr_locale, sizeof(struct sockaddr_in) ) == -1) {
    perror("Client : probleme sur bind");
    freeaddrinfo(res);
    close(descript);
    exit(EXIT_FAILURE);
  }

  /* Recuperation du n° port local */
  long_adr = sizeof(Adr_locale);
  getsockname(descript, (struct sockaddr *) &Adr_locale, &long_adr);
  fprintf(stdout, "Client: n° port alloue' = %d\n",
  ntohs(Adr_locale.sin_port));

  /* Initialisation sockaddr pour envoi/recept de messages */
  memset(&Adr_serveur, 0, sizeof(Adr_serveur));
  Adr_serveur.sin_family = AF_INET;
  Adr_serveur.sin_addr = ((struct sockaddr_in *) res->ai_addr)->sin_addr;
  Adr_serveur.sin_port = htons(port);
  freeaddrinfo(res);

  /* Envoi d'un message */
  nb_car = sendto (descript, mess_emis, sizeof (mess_emis), 0, (struct sockaddr *) &Adr_serveur, sizeof(Adr_serveur));
  if (nb_car == -1) {
    perror("Client : erreur sur sendto");
    close(descript);
    exit(EXIT_FAILURE);
  }
  fprintf(stdout, "Client: j'ai emis %zd caracteres correspondant a la chaine '%s'\n", nb_car, mess_emis);

  /* Reception d'un message */
  long_adr = sizeof(Adr_serveur);
  nb_car = recvfrom (descript, mess_recu, sizeof(mess_recu) - 1, 0, (struct sockaddr *) &Adr_serveur, &long_adr);
  if (nb_car == -1) {
    perror("Client : erreur sur recvfrom");
    close(descript);
    exit(EXIT_FAILURE);
  }
  mess_recu[nb_car] = '\0';
  fprintf(stdout, "Client: j'ai recu %zd caracteres correspondant a la chaine '%s'\n", nb_car, mess_recu);

  /* Fermeture de la socket */
  close(descript);
  return 0;
}
