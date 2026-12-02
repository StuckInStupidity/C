/*********************************************************************/
/* Serveur "ping pong" : renvoie au client tout ce qu'il envoie       */
/*     Fichier echo.c                                                 */
/* A Compiler par: gcc echo.c core.c -o echo                          */
/*                                                                    */
/*                                                                    */
/* Essai :  ./echo 0              (le systeme choisit le port)         */
/*          nc localhost <port>   ou   ./poll localhost <port>         */
/*********************************************************************/

#define _POSIX_C_SOURCE 200112L
#include <signal.h>
#include "reseau.h"

/*
 * Attend UN client, puis boucle : lit ce qu'il envoie, l'affiche et le
 * lui renvoie. Rend 0 quand le client se deconnecte, -1 en cas d'erreur.
 */
static int servir_client(int descript) {
  struct sockaddr_storage Adr_client;
  socklen_t long_adr = sizeof(Adr_client);
  int descript_courant;
  char mess_recu[BUFFER_SIZE];
  char reponse[BUFFER_SIZE + 64];
  ssize_t n;
  int len;

  printf("\tServeur : en attente de connexion...\n");

  if ((descript_courant = accept(descript, (struct sockaddr *) &Adr_client, &long_adr)) == -1) {
    perror("\tServeur : erreur sur accept");
    return -1;
  }
  printf("\tServeur : connexion acceptee...\n");

  while ((n = read(descript_courant, mess_recu, sizeof(mess_recu) - 1)) > 0) {
    mess_recu[n] = '\0';
    /* On enleve le retour a la ligne envoye par nc, pour l'affichage */
    mess_recu[strcspn(mess_recu, "\r\n")] = '\0';
    printf("\tServeur: j'ai recu du client : %s\n", mess_recu);

    len = snprintf(reponse, sizeof(reponse), "pong : %s\n", mess_recu);
    if ((size_t) len >= sizeof(reponse)) len = (int) sizeof(reponse) - 1;
    if (send_request(descript_courant, reponse, (size_t) len) == -1) {
      perror("\tServeur : erreur d'envoi");
      break;
    }
  }
  if (n == -1) perror("\tServeur : erreur de reception");
  else printf("\tServeur : le client s'est deconnecte\n");

  close(descript_courant);
  return n == -1 ? -1 : 0;
}

int main(int argc, char **argv) {
  const char *port = argc > 1 ? argv[1] : ECHO_PORT;
  int descript;
  int ret;

  setvbuf(stdout, NULL, _IOLBF, 0);   /* affichage immediat, meme redirige */
  signal(SIGPIPE, SIG_IGN);

  if ((descript = create_srv_socket(port)) == -1) {
    fprintf(stderr, "\tServeur : port %s : %s\n", port, net_error);
    exit(EXIT_FAILURE);
  }

  if (listen(descript, BACKLOG) == -1) {
    perror("\tServeur : erreur sur listen");
    close(descript);
    exit(EXIT_FAILURE);
  }
  /* Port 0 demande : on affiche le port reellement alloue (cf. livre) */
  printf("Le numero de port alloue est : %d\n", get_local_port(descript));

  ret = servir_client(descript);

  printf("\tServeur: j'ai fini\n");
  close(descript);
  return ret == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
