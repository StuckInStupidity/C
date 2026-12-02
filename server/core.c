/*********************************************************************/
/* Briques de base reutilisees par les complements                    */
/*     Fichier core.c                                                 */
/* A Compiler avec le programme qui l'utilise, ex :                   */
/*     gcc echo.c core.c -o echo                                      */
/*********************************************************************/

#define _POSIX_C_SOURCE 200112L
#include <errno.h>
#include "reseau.h"

const char *net_error = NULL;   /* motif de la derniere erreur */

/*
 * Client : se connecte a host:port en TCP.
 * family = AF_UNSPEC (IPv4 ou IPv6) ou AF_INET (IPv4 seulement).
 * Rend le descripteur de la socket connectee, ou -1 (motif dans net_error).
 */
int connect_socket(const char *host, const char *port, int family) {
  struct addrinfo hints, *res = NULL, *p;
  int descript = -1;
  int err;

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = family;
  hints.ai_socktype = SOCK_STREAM;      /* TCP */

  if ((err = getaddrinfo(host, port, &hints, &res)) != 0) {
    net_error = gai_strerror(err);
    return -1;
  }

  /* On essaie chaque adresse jusqu'a ce qu'une connexion marche */
  for (p = res; p != NULL; p = p->ai_next) {
    if ((descript = socket(p->ai_family, p->ai_socktype, p->ai_protocol)) == -1) continue;
    if (connect(descript, p->ai_addr, p->ai_addrlen) == 0) break;
    close(descript);
    descript = -1;
  }
  freeaddrinfo(res);

  if (descript == -1) net_error = "connexion impossible avec le serveur";
  return descript;
}

/*
 * Serveur : cree une socket TCP attachee (bind) au port donne, sur toutes
 * les interfaces (AI_PASSIVE = INADDR_ANY du livre). Il reste a faire
 * listen() puis accept(). Rend le descripteur, ou -1 (motif dans net_error).
 */
int create_srv_socket(const char *port) {
  struct addrinfo hints, *res = NULL, *p;
  int descript = -1;
  int oui = 1;
  int err;

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_PASSIVE;

  if ((err = getaddrinfo(NULL, port, &hints, &res)) != 0) {
    net_error = gai_strerror(err);
    return -1;
  }

  for (p = res; p != NULL; p = p->ai_next) {
    if ((descript = socket(p->ai_family, p->ai_socktype, p->ai_protocol)) == -1) continue;

    /* Sans ca, relancer juste apres un arret donne "Address already in use" */
    setsockopt(descript, SOL_SOCKET, SO_REUSEADDR, &oui, sizeof(oui));

    if (bind(descript, p->ai_addr, p->ai_addrlen) == 0) break;
    close(descript);
    descript = -1;
  }
  freeaddrinfo(res);

  if (descript == -1) net_error = "bind impossible sur ce port";
  return descript;
}

/*
 * Rend le n° de port local de la socket (celui choisi par le systeme si on
 * a demande le port 0), ou -1.
 */
int get_local_port(int descript) {
  struct sockaddr_storage adr;
  socklen_t long_adr = sizeof(adr);

  if (getsockname(descript, (struct sockaddr *) &adr, &long_adr) == -1) return -1;
  if (adr.ss_family == AF_INET) return ntohs(((struct sockaddr_in *) &adr)->sin_port);
  if (adr.ss_family == AF_INET6) return ntohs(((struct sockaddr_in6 *) &adr)->sin6_port);
  return -1;
}

/*
 * TCP est un flux : write peut envoyer moins d'octets que demande.
 * On boucle jusqu'a avoir tout envoye. Rend 0, ou -1 en cas d'erreur.
 */
int send_request(int descript, const char *buffer, size_t len) {
  size_t total = 0;
  ssize_t n;

  while (total < len) {
    n = write(descript, buffer + total, len - total);
    if (n == -1) {
      if (errno == EINTR) continue;     /* interrompu par un signal : on recommence */
      return -1;
    }
    total += (size_t) n;
  }
  return 0;
}
