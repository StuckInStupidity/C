/*********************************************************************/
/* Communication par socket: programme du client                      */
/*     Fichier cli_TCP.c                                              */
/* A Compiler par: gcc cli_TCP.c -o cli_TCP                           */
/*********************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <unistd.h>

#ifndef LONGUEUR_MAX
#define LONGUEUR_MAX 256
#endif

#define TAILLE_MESS 128

/* TCP est un flux : un send/recv peut ne transferer qu'une partie des
   octets demandes. Ces deux fonctions bouclent jusqu'a avoir tout transfere.
   Elles renvoient 0 si tout s'est bien passe, -1 sinon (erreur ou
   connexion fermee par l'autre cote). */
static int envoyer_tout(int sock, const char *buf, size_t taille) {
  size_t total = 0;
  while (total < taille) {
    ssize_t n = send(sock, buf + total, taille - total, 0);
    if (n <= 0) return -1;
    total += n;
  }
  return 0;
}

static int recevoir_tout(int sock, char *buf, size_t taille) {
  size_t total = 0;
  while (total < taille) {
    ssize_t n = recv(sock, buf + total, taille - total, 0);
    if (n <= 0) return -1;
    total += n;
  }
  return 0;
}

int main(void) {
  struct addrinfo hints, *res;
  struct sockaddr_in Adr_serveur;
  char machine_serveur[LONGUEUR_MAX];
  char machine_cliente[LONGUEUR_MAX];
  char mess_emis[TAILLE_MESS];
  char mess_recu[TAILLE_MESS];

  int descript;
  int port;
  int i;

  /* Initialisation du nom de la machine locale */
  gethostname(machine_cliente, LONGUEUR_MAX);

  /* Obtention du nom du serveur */
  fprintf(stdout,"Entrez le nom de la machine serveur : ");
  if (fscanf(stdin,"%255s", machine_serveur) != 1) {
    fprintf(stderr,"Erreur client : nom de serveur invalide\n");
    exit(EXIT_FAILURE);
  }
  fprintf(stdout,"Le client est sur %s,le serveur sur %s\n", machine_cliente,machine_serveur);

  /* Obtention de l'adresse IP de la machine serveur
     (getaddrinfo remplace gethostbyname, obsolete) */
  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  if (getaddrinfo(machine_serveur, NULL, &hints, &res) != 0) {
    fprintf(stderr,"Erreur client : echec getaddrinfo sur %s\n",
    machine_serveur) ;
    exit(EXIT_FAILURE) ;
  }

  /* Obtention du n° de port a utiliser */
  fprintf(stdout,"Quel est le n° de port du serveur : ");
  if (fscanf(stdin,"%d",&port) != 1) {
    fprintf(stderr,"Erreur client : numero de port invalide\n");
    freeaddrinfo(res);
    exit(EXIT_FAILURE);
  }

  /* Creation de la socket */
  if ((descript = socket (AF_INET, SOCK_STREAM, 0)) == -1) {
    perror("Erreur client : probleme creation socket");
    freeaddrinfo(res);
    exit(EXIT_FAILURE);
  }
  fprintf(stdout,"Client : socket creee\n");

  /* Preparation de la structure sockaddr_in */
  memset(&Adr_serveur, 0, sizeof (struct sockaddr_in));
  Adr_serveur.sin_family = AF_INET;
  Adr_serveur.sin_port = htons(port);
  /* Transferer l'adr IP du serveur donnee par getaddrinfo vers la structure Adr_serveur */
  Adr_serveur.sin_addr = ((struct sockaddr_in *) res->ai_addr)->sin_addr;
  freeaddrinfo(res);

  /* Connexion sur le serveur */
  if (connect(descript, (struct sockaddr *) (&Adr_serveur), sizeof (struct sockaddr_in)) == -1) {
    perror("Client: probleme connexion");
    close(descript);
    exit(EXIT_FAILURE);
  }
  fprintf(stdout,"Client: connexion reussie avec %s\n",
  machine_serveur);

  /* Envoi de 10 messages sur la socket et reception des reponses du serveur
     et d'un 11e commencant par F pour signaler la fin des messages */
  for (i=1; i<=11; i++) {
    /* On envoie un message sur la socket */
    memset(mess_emis, 0, sizeof(mess_emis));
    if(i==11) snprintf(mess_emis, sizeof(mess_emis), "F Fin des messages");
    else snprintf(mess_emis, sizeof(mess_emis), "%d Message du client", i);
    if (envoyer_tout(descript, mess_emis, sizeof(mess_emis)) == -1) {
      fprintf(stderr,"Client: erreur d'envoi ou connexion fermee\n");
      break;
    }
    fprintf(stdout," Client: j'ai envoye : %s\n", mess_emis);

    sleep (1) ;
    /* On attend une reponse sur la socket */
    if (recevoir_tout(descript, mess_recu, sizeof(mess_recu)) == -1) {
      fprintf(stderr,"Client: erreur de reception ou connexion fermee\n");
      break;
    }
    mess_recu[sizeof(mess_recu) - 1] = '\0';
    fprintf(stdout," Client: j'ai recu : %s\n", mess_recu);
  }

  fprintf(stdout,"Client: j'ai fini\n") ;
  close(descript);
  return 0;
}

/*
 * Exemple d'exécution, côté client
 *
 *   cosinus> gcc cli_TCP.c -o cli_TCP
 *   cosinus> ./cli_TCP
 *   Entrez le nom de la machine serveur : sinus
 *   Le client est sur cosinus,le serveur sur sinus
 *   Quel est le n° de port du serveur : 1033
 *   Client : socket creee
 *   Client: connexion reussie avec sinus
 *    Client: j'ai envoye : 1 Message du client
 *    Client: j'ai recu : reponse numero 1
 *    Client: j'ai envoye : 2 Message du client
 *    Client: j'ai recu : reponse numero 2
 *    ...
 *    Client: j'ai envoye : F Fin des messages
 *    Client: j'ai recu : reponse numero 11
 *    Client: j'ai fini
 */
