/*********************************************************************/
/* Communication par socket: programme du serveur                     */
/*     Fichier serv_TCP.c                                             */
/* A Compiler par: gcc serv_TCP.c -o serv_TCP                         */
/*********************************************************************/

/* Serveur en mode TCP */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <unistd.h>

/** Le port 0 permet d'allouer dynamiquement la socket */
#define PORT 0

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
  int descript;                 /* descripteur socket d'ecoute */
  int descript_courant;         /* descripteur socket de service */
  struct sockaddr_in Adr_sock;
  struct sockaddr_in Adr_instance;
  char reponse[TAILLE_MESS];
  char mess_recu[TAILLE_MESS];
  char nom_serveur[LONGUEUR_MAX];
  socklen_t long_adr;
  int i;

  /* Initialisation nom du serveur */
  gethostname(nom_serveur, sizeof(nom_serveur));

  /* Creation socket d'ecoute */
  if ((descript = socket (AF_INET, SOCK_STREAM, 0)) == -1) {
    perror ("\tServeur : probleme creation socket");
    exit(EXIT_FAILURE);
  }

  /* Initialisation de la structure Adr_sock */
  memset(&Adr_sock, 0, sizeof (Adr_sock));
  Adr_sock.sin_family = AF_INET;
  Adr_sock.sin_addr.s_addr = htonl(INADDR_ANY);
  Adr_sock.sin_port = htons(PORT);

  /* Attachement de la socket: allocation d'un n° de port */
  if (bind(descript, (struct sockaddr *) &Adr_sock, sizeof (Adr_sock)) == -1) {
    perror("\tServeur : probleme sur bind");
    close(descript);
    exit(EXIT_FAILURE);
  }

  /* Recuperation du n° de port alloue' a la socket */
  long_adr = sizeof(Adr_sock);
  if (getsockname(descript, (struct sockaddr *) &Adr_sock, &long_adr) == -1) {
    perror("\tServeur : erreur sur getsockname");
    close(descript);
    exit(EXIT_FAILURE);
  }
  fprintf(stdout,"Le numero de port alloue est : %d\n", ntohs(Adr_sock.sin_port));

  /* Nbre de connexions en attente limite' a 5 */
  if (listen(descript, 5) == -1) {
    perror("\tServeur : erreur sur listen");
    close(descript);
    exit(EXIT_FAILURE);
  }

  fprintf(stdout,"\n\tServeur : en attente de connexion...\n");

  /* Accepter une requete : on recupere dans Adr_instance le n° de port et l'adr IP du client qui s'est connecte */
  long_adr = sizeof(Adr_instance);
  if ((descript_courant=accept(descript, (struct sockaddr *)(&Adr_instance), &long_adr)) == -1){
    perror("\tServeur : erreur sur accept");
    close(descript);
    exit(EXIT_FAILURE);
  }
  printf("\tServeur : connexion acceptee...\n");

  i=1;
  do {
    /* Si le client se deconnecte sans envoyer 'F', on sort de la boucle */
    if (recevoir_tout(descript_courant, mess_recu, sizeof(mess_recu)) == -1) {
      fprintf(stderr,"\tServeur: erreur de reception ou connexion fermee par le client\n");
      break;
    }
    mess_recu[sizeof(mess_recu) - 1] = '\0';
    fprintf(stdout,"\tServeur: j'ai recu du client : (%d) %s \n", i, mess_recu);

    memset(reponse, 0, sizeof(reponse));
    snprintf(reponse, sizeof(reponse), "reponse numero %d", i++);
    if (envoyer_tout(descript_courant, reponse, sizeof(reponse)) == -1) {
      fprintf(stderr,"\tServeur: erreur d'envoi ou connexion fermee par le client\n");
      break;
    }
    fprintf(stdout,"\tServeur: j'ai envoye au client : %s \n", reponse);
  } while (mess_recu[0] != 'F');

  fprintf(stdout,"\tServeur: j'ai fini\n");
  close(descript_courant); /* ferme les sockets */
  close(descript);
  return 0;
}

/*
 * Exemple d'exécution :
 *   Les programmes du serveur et du client ont été exécutés sur deux machines
 *   distinctes reliées en réseau, l'une qui s'appelle sinus et l'autre cosinus.
 *
 *   sinus> gcc serv_TCP.c -o serv_TCP
 *   sinus> ./serv_TCP
 *   Le numero de port alloue est : 1033
 *
 *        Serveur : en attente de connexion...
 *        Serveur : connexion acceptee...
 *        Serveur: j'ai recu du client : (1) 1 Message du client
 *        Serveur: j'ai envoye au client : reponse numero 1
 *        Serveur: j'ai recu du client : (2) 2 Message du client
 *        Serveur: j'ai envoye au client : reponse numero 2
 *        ...
 *        Serveur: j'ai recu du client : (10) 10 Message du client
 *        Serveur: j'ai envoye au client : reponse numero 10
 *        Serveur: j'ai recu du client : (11) F Fin des messages
 *        Serveur: j'ai envoye au client : reponse numero 11
 *        Serveur: j'ai fini
 */
