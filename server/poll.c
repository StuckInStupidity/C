/*****************************************************************
 * poll.c : un mini "nc" (netcat) pour illustrer poll()           *
 *                                                                *
 *  poll() attend PLUSIEURS descripteurs a la fois (le clavier et *
 *  la socket) et dit lesquels sont prets : on lit alors sans     *
 *  jamais bloquer a tort. C'est la boucle de run_client de       *
 *  irc/miniIRC.c, ici en version minimale.                       *
 *                                                                *
 *  Fin de l'entree (^D) : shutdown(SHUT_WR) dit au serveur "j'ai *
 *  fini d'ecrire" (il voit read rendre 0) mais on continue a     *
 *  lire ses dernieres reponses jusqu'a ce qu'il ferme.           *
 *                                                                *
 * Essai :   ./echo 0                       (affiche le port)     *
 *           ./poll 127.0.0.1 <port>        puis taper du texte   *
 *****************************************************************/

#define _POSIX_C_SOURCE 200112L
#include <poll.h>
#include <signal.h>
#include <errno.h>
#include "reseau.h"

int main(int argc, char **argv) {
  struct pollfd fds[2];
  char buf[BUFFER_SIZE];
  ssize_t n;
  int sock;
  int ret = 0;                          /* code de sortie */

  setvbuf(stdout, NULL, _IOLBF, 0);
  signal(SIGPIPE, SIG_IGN);

  if (argc != 3) {
    fprintf(stderr, "Utilisation : %s <hote> <port>\n", argv[0]);
    return 1;
  }

  if ((sock = connect_socket(argv[1], argv[2], AF_UNSPEC)) == -1) {
    fprintf(stderr, "poll: %s\n", net_error);
    return 1;
  }
  fprintf(stderr, "[connecte a %s:%s]\n", argv[1], argv[2]);

  fds[0].fd = STDIN_FILENO;             /* ce que je tape */
  fds[0].events = POLLIN;
  fds[1].fd = sock;                     /* ce que le serveur dit */
  fds[1].events = POLLIN;

  while (1) {
    if (poll(fds, 2, -1) == -1) {       /* -1 : attendre sans limite */
      if (errno == EINTR) continue;     /* interrompu par un signal : on recommence */
      perror("poll");
      ret = 1;
      break;
    }

    /* Le serveur a parle (POLLHUP : il est parti, read rendra 0) */
    if (fds[1].revents & (POLLIN | POLLHUP | POLLERR)) {
      n = read(sock, buf, sizeof(buf));
      if (n == -1) {
        perror("read");
        ret = 1;
        break;
      }
      if (n == 0) {
        fprintf(stderr, "[connexion fermee par le serveur]\n");
        break;
      }
      if (write(STDOUT_FILENO, buf, (size_t) n) == -1) {
        ret = 1;
        break;
      }
    }

    /* J'ai tape quelque chose */
    if (fds[0].revents & (POLLIN | POLLHUP)) {
      n = read(STDIN_FILENO, buf, sizeof(buf));
      if (n <= 0) {                     /* ^D : plus rien a envoyer */
        shutdown(sock, SHUT_WR);
        fds[0].fd = -1;                 /* poll ignore les fd negatifs */
      } else if (send_request(sock, buf, (size_t) n) == -1) {
        perror("send");
        ret = 1;
        break;
      }
    }
  }

  close(sock);
  return ret;
}
